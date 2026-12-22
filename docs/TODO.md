# Open tasks (Tom and Claude)

Tom, 2026-10-12: "start keeping a list of tasks we need to do - both you
and me." Kept up to date with every push (CLAUDE.md); finished items go
to Done with their version. Synced to the Project as claude/TODO.md.
Reviewed 2026-12-05 (Tom: "Make sure there aren't false entries"): every open item checked against
later versions, the Project's notes and the other repos; the closed ones are at the top of Done, each with why.

## Tom
- [ ] **Tom: the code review's open three** (v0.258.1 fixed the rest - Tom, 2026-12-01: "fix the issues, testing
      each one"; `docs/CODE_REVIEW_TODO.md` "The fixes" says how each was checked): **M7** (play.cpp's size - five
      steps proposed there, no behaviour change, a version each: say when), **m13** (with M7), **m14** (the switches
      as one table - with the next new switch). And C1's second half, **refusing a program whose checksum isn't the
      profile's**, was left out on purpose: a same-size copy of another printing or a translation would be locked
      out - say if you want it anyway.
- [ ] v0.258.1 **Tom: a card pulled and put back mid-game** (code review m7): the engine mounts it again by itself
      now (a failed open with nothing of the game's open and the card's root unreadable) - try it on a board once:
      pull the card in a game, put it back, then save or walk into a new area.
- [ ] v0.222.0 **Tom: the overland's movement pad** (Tom, 2026-11-27: "We should be able to use the Combat movement
      button layout"): on PoolRad's wilderness and Champions' / Death Knights' / the Dark Queen's overlands the
      fight's 8-way pad - 480x320 the 3 x 3 pad (no Select in its middle), 320x240 / 5.0" the fight's row (7 8 9 4
      Menu-Keys 6 1 2 3, Map and Game beside it); an arrow = a step that way (`play::overland_dir`, new in play.h -
      the PortMaster port needn't call it). PoolRad's diagonals greyed (its wilderness steps four ways). Seen: QEMU
      4.0" on PoolRad's wilderness (north 25,11 -> 25,10, east -> 26,10, a greyed diagonal nothing); the Krynn
      overlands built only.
- [ ] v0.222.0 **Tom: the overland map's size** (Tom, 2026-11-27: "test whether the display is big enough"): QEMU's
      4.0" on PoolRad's wilderness - 9 px a square (the 3D maps' scale), walls 1 px, the places 4 px orange squares,
      16 x 16 squares round the party; legible on the real pixels, but small, and the strip's lower half is empty.
      A zoom (e.g. 10 x 10 squares at 15 px, the window following the party) is easy to add - your call after a
      look on the board (screenshot sent 2026-11-27).
- [ ] v0.219.0 (Tom, 2026-11-26): bows shoot twice a round (they always did - every game's bow type has 4
      half-attacks; the v0.218.0 note's "one a round" came from the test's made-up bow, now a real one); holy water
      a missile weapon only at foes it hurts (PoolRad's / Gateway's undead, 1d6 + 1 - the other games' holy water does
      nothing to anyone in the engine, as their item rows); after a Quick fight a member Quick switched to a missile
      weapon readies its weapon and shield again (Darkness save A's test fight: two members AC -4 -> -7). Checked: host
      test (darts / bow / composite bow, holy water at a goblin and at an undead), fightfuzz with random Quick switches
      and bows (PoolRad, Curse, Darkness, Gateway, Champions, the Queen: 0 problems; 57 restores). Tom: on a board, a
      fighter with sword + shield and a bow on Quick - after the fight, View shows the sword and shield readied.
- [ ] v0.218.0 **Tom: Quick Actions' weapon by its damage** (Tom, 2026-11-25): one of your own Quick characters (Quick
      Actions on) readies the weapon with the most damage expected a round - attacks (bows / darts' rate of fire, the
      ammunition left), the chance to hit the foe's AC, the average damage with Strength, Dexterity and pluses as the game
      works them out (the AD&D 1E Thrown Weapons rule decides whether darts get Strength's damage); next to a foe the
      melee weapons, else the missile weapons that reach a foe in sight. Flasks of oil are an item: thrown with Items
      ticked, not by Missile. NPCs and monsters keep the games' own rating. Checked: host test (darts with an 18/00's +6
      over a bow, a +3 bow over plain darts, the oil only with Items, the sword next to a foe), fightfuzz with random
      Quick switches and bows (PoolRad, Curse, Secret, Darkness, Treasures, Knights, the Queen: 0 problems). Not yet seen
      in a real fight on a board - Tom: a fighter with darts and a bow on Quick. Holy water: answered (v0.219.0).
- [ ] v0.213.3 **Tom: the 5.0\"'s menus no longer jump** (Tom, 2026-11-22: Audio's Volume, Display's, Game Play's
      and Enhancements' keys - the screen "pulses to the left"): each key saved the settings to the internal flash,
      and a flash write cuts the PSRAM off - the RGB panel's picture is read from there. The 5.0\" now keeps its
      settings, display fixes and touch calibration on the card (/GOLDBOX/_CYD/*.bin; the old flash copy read until
      then - your settings carry over). Built only: QEMU's panel isn't a real RGB bus. Tom: the same keys again.
- [ ] (its size: v0.222.0's item above) v0.213.0 **Tom: try the Enhanced Map/Party Display map on PoolRad's wilderness** (Tom, 2026-11-22: "Build it for PoolRad
      first and I'll test it"; SPEC 4): walk the wilderness - walls where a step is refused (sea, coast, the
      stinking river until the land is healed, the north edge), orange squares where the scripts have a place, the
      arrow where the party is; the window (16 of the area's 36 rows) holds while the party walks in it and centres
      again 3 rows from an edge (v0.213.1 - Tom: the arrow stood still going north / south). Big enough,
      or zoom / panning controls (Tom's idea)? Then the same for Champions, Death Knights, Darkness, the Dark Queen
      (their overland scripts refuse steps - probe them at the scan) and Curse's travel map.
      Checked: playsim MAPASCII=1 (area 26 save B against its own 5 x 5 view), QEMU 4.0" S3 firmware (load,
      three steps east - the arrow and window followed), host tests (find_places, onto / step_refused).
      For the PortMaster port: `play::map_place(x, y)` is new in play.h (its panel can draw the places).
- [ ] v0.243.0 **The Character Editor** (Tom, 2026-11-29; SPEC 11, docs/character_editor.md): Game menu - Cheats -
      Character Editor ("Save your game first"), at the exploring / travel menu. Tabs Stats (name, stats, hit points,
      experience, levels, coins, age, condition: - / +, a tap on a value types it), Items (Ready, Remove, Id, Uncurse,
      -1 / +1), Add Item (the game's items, magic ones or all, Find A-Z), Spells (learn into the book), Effects (take
      off); Limits Game's / None; Undo All; Back keeps. Tom: try it on a board (2.8" and 4.0" checked in QEMU only),
      save, and load the save in the game again.
- [ ] v0.216.0 **Clean Up Game Files** (Tom, 2026-11-24: "a function ... to cleanup the files copied to the device
      ... except I want to leave all the PDFs"): Settings - System - Clean Up Game Files (the port: its main menu, beside
      Rescan Game Files). Removes what the engine never reads (DOSBox, GOG installer / Galaxy files, Steam launcher
      scripts and confs, the Companion's program and pictures, DOS drivers / tools, the Dark Queen's non-AdLib music, the
      Launcher folder but its box art); keeps game files, saves, SAVE* folders, icons, the Companion's journal files,
      every PDF, and anything unknown (listed). Report: _CYD/CLEANUP.TXT. On Tom's lists: about 11 MB a GOG set, 83 MB
      the Steam set (on copies of the Project's zips). Kept on purpose: Darkness's INTRO.ACF / .BMA (its intro movie,
      an open question above). Tom: run it on a card / device, then play a game of each release.
- [ ] v0.210.9 (Tom, 2026-11-18 20:01: "make them uniform ... scroll the list one at a time ... Next and
      Prev ... like PgDn and PgUp"): every game's spell lists - Up / Down a line at a time, the window
      scrolling a line past its edge (the heading above shown when scrolling up to its first spell), Next /
      Prev a page whenever there's more (the Dark Queen's too; SPEC 12). Checked: playsim - Curse's Shara
      (down through two scrolls, Next, up past the top, Prev), the Dark Queen's Lenduira; navcheck Curse,
      Darkness, Queen, Champions (only the old Save Which failure). Tom: try it on a board. The Dark Queen
      question (scroll bar or Next / Prev) is answered by this.
- [ ] v0.210.6 (Tom, 2026-11-18 13:43: "let's try it"): the 5.0"'s touch chip reset with its start-up
      sync (v0.210.1's - INT held low, the better taps) except while music plays: as a song starts the
      I2S channel closes, the chip is reset RST only (INT never driven), the channel opens again; as it
      ends (audio_stop, or a sound effect after it) the other way (hal/audio.cpp lrck_switch, ui.cpp
      touch_for_music, Touch_GT911_Bars::restart). Each switch ~0.12 s without touch. Tom: taps between
      songs as good as v0.210.1's? the music clean? sound effects (no music) clean - they play with the
      synced chip, as before v0.210.2?
- [ ] v0.210.3 (Tom, 2026-11-18): the intro music paused / dropped out at each screen change on the
      classic boards (the 3.5": "a couple of off pauses" in the Dark Queen's) - the game's loop filled
      the music's ring (16 KB, 0.74 s there) only between its work, and a screen change's picture
      loads kept it away longer. Now the ring is also filled from inside the card reads
      (`plat::busy_hook`, play.cpp music_busy - every 50 ms at most; the serial line's "[music] song
      N stopped (K fills inside card reads)" counts them). And the title music starts with the title's
      first screen on show (it began a good second before - the 4.0" S3, Tom). Tom: listen on a
      classic board (Death Knights, the Dark Queen); if a drop-out stays, at which screen.
- [ ] **Buck Rogers games? SET ASIDE (Tom, 2026-11-16: "disregard the Buck Rogers games for now" - don't raise it) (Tom, 2026-11-16: Countdown to Doomsday, Matrix
      Cubed - same engine, XXVc rules, no GOG / Steam, only 90s backups)**:
      Claude's assessment sent. The plan, if Tom goes ahead: after the Krynn
      games. First a file survey of his copies (zips in the Project, plus
      manual / log book scans if he has them). New work: the XXVc rules layer
      (races, careers, percentile skills, tech in place of spells), shared by
      both games, and Countdown's space travel / ship combat. Library art:
      the scan makes the picture from the game's own title screen; no art of
      ours, no logos (Buck Rogers is a trademark). Tom to decide and upload.
- [ ] Show Rolls (2026-10-31, Settings, on by default): in a fight the
      panel's last rows show "To Hit: 17+2=19" / "Needed: 14" /
      "Damage: 4+3=7", spells' saves and damage. Is the light grey
      readable on your screens? Is "Needed" (20 - AC, modifiers counted
      from THAC0 20) the form you want, or the THAC0 / AC themselves?
- [ ] Enhanced Map/Party Display buttons for the 5.0" strip's y 381-479 (Tom: to design);
      what the 5.0"'s Map key does with the strip on; taps on the strip
      (dropped for now). Tom: try the strip on the 5.0" (both Rotate 180
      settings - the strip stays at the right as you look at it).
- [ ] Tom: time a game's start on a board after Rescan (QEMU says ~1 s).
- [ ] Tom: Gateway's VGA on the S3 / C5 boards (the colours, the wilderness water flowing) - and whether to offer
      EGA there as a choice (the original's setup had both; the engine has none for Darkness either).
- [ ] Tom: play the Dark Queen (Play on since darkqueen5): the Taladas
      overland (arrow keys step; the turns are the diagonals ahead), its
      cities and places, the icon picker (Alter -> Icon, and after a new
      character's name).
- [ ] Tom: after v0.235.0, Rescan and look at Treasures' J1 (Journal - entry 1) on a board.
- [ ] Tom (2026-11-06): the 480x320 Game / Look keys are too large - that
      space under the Enhanced Map/Party Display panel was meant for Companion features once
      the games run well; revisit then.

## Claude
- [ ] Turef: Skomp's boar square 9,4 answers only a step east from 8,4 - a side the playsim's MAPPATH (and
      `map_secret`'s plain-wall rule) takes for wall. Check what the Enhanced Map/Party Display map draws there.
- [ ] Save Slot Info's map of the save (v0.208.0, with a side panel): the
      originals' stock saves (the party not yet begun: "Square 7,13", time
      00:00) give no map - right? Seen with a map, place and arrow (PortMaster
      port, saves made by the engine, 1280 x 720): PoolRad, Curse, Secret,
      Darkness, Knights, Treasures; Champions overland: none (right). Not
      looked at: Gateway; the 480x320 boards.
- [ ] Maybe later: the Dark Queen's creation Modify holds two Makings
      (134 KB, +24.5 KB) - Modify could borrow creation's tables.
- [ ] Map labels for towns (Tom, 2026-11-14, later): one 5 x 7 letter on a
      square (fits 12 or 11 px): I Inn, T Tavern, H Healer / temple, L Trainer
      (Level up - Tom), S Shop (not "$" - unreadable that small - Tom), V
      Vault; where each place is from the scripts (shops / temples /
      training: their calls; inns / taverns: their text). Mockup 2026-11-14:
      PoolRad's New Phlan (playtest_poolrad.md's event squares), white letters.
      Tom's later ideas: the letters in a colour of their own (not white); the
      legend under the 11 px map has room for about 3 lines - each place as a
      word with its letter in the map letters' colour and the rest white
      ("Tavern": T coloured); more letters D Docks, C Clerk.
- [ ] **Gold Box Companion's features** (Tom, 2026-11-30; the Project's claude/gbc_features_facts.md). Tom's picks:
  - [x] Cheats **Auto-Identify** and **Weak Enemies** - v0.256.0 (the Cheats page's switches on a second screen).
  - [x] The PortMaster port / the Android app: lines for `Options::auto_identify` / `weak_enemies` on their
        Cheats pages when they move their pin past 0.256.0 (their own chats). (done - PM main.cpp, 2026-12-05)
  - [ ] Waiting on the other chats' maps: **fog of war** (a cheat), **map notes**, the **stitched world maps**.
  - [ ] Low priority: a random name maker.
  - [x] XP bar on the Enhanced Map/Party Display's party card, the classes / state line moved under the name, both bars at the
        foot (Tom picked it from mockups, 2026-11-30) - v0.255.0.
  - Not picked yet: the scripts' event numbers on the map, a map saved as a picture, store / restore memorized
    spells, auto-ammo, levels without a hall, save tools, PoolRad paladins / rangers / monks, monster manual.
- [ ] Curse: a Shadowdale save came back in Curse's script 81 with town 1 - a dead end there (no Journey list, no
      Inn: towns 0-4 are script 80's); not reproduced (from the Curse play-through). If seen again: the steps that made it.
- [ ] fightfuzz Curse seed 11, fight 0 (the PortMaster session's games folder, another save A): "!! RULE R10" - past
      round 120, no attack since 65; not reproduced here with this repo's save A (150 more fights, 0 rule breaks).
- [ ] Champions: which game event plays which sound effect - the set matches DOSBox (35 sounds, 2026-11-29), the
      mapping of event to effect not compared.

## For the PortMaster and Android chats (their sessions move the pins)
- [x] PortMaster v0.53.2 (2026-12-05) took the five notes left for it here: Thrown Strength and Scroll Bundles as
      Enhancements lines; `play::titles()` over Darkness's intro movie (this repo's v0.264.3 - the panel had stood
      beside it); `kScanTag` "scan 9" (older Treasures journals made anew); Coin Exchange's help names Champions.
      `play::overland_dir` not used: the port's D-pad steps there through `move_keys`.

## The cluebook maps (Tom, 2026-11-27: the Companion's maps from the cluebooks, with their markers)
- [x] A checking tool (tools/cluebook): each Steam cluebook map found and matched to its game map by itself.
- [ ] Reading each side's symbol (wall / door / secret door / archway / stairs) reliably in every book's style -
      the dotted grid lines and room numbers fool the first tries.
- [ ] Pools of Darkness: maps drawn as four quarters (done v0.231.0); the GOG cluebooks (Tom added them).
- [x] v0.239.0: the Dark Queen's Steam cluebook (tools/cluebook/queen.py, pieces_QUEEN.json): 15 of 20 maps.
- [x] v0.264.0 (Tom, 2026-12-04 22:28: "use the gamebanshee and other online resources" - GameBanshee has no Dark
      Queen; the Electronic Gamer's walkthrough's notes used): Naulidis - map 14's rows 0 - 6 and 18 - 26 drawn in place,
      rows 7 - 17 seven squares west (three pieces); the Passageway and Air Bubble (map 14's [0, 27, 7, 39], page 7);
      Aldinanachru's Guest Room ([0, 0, 13, 11]) and Ground ([0, 12, 13, 28]) levels of map 58; the Tower of Flame's
      Level 2 ([0, 0, 16, 11] + [0, 11, 12, 15]) and Level 3 ([16, 0, 28, 11]) of map 62; Hawkbluff's Level Three
      ([14, 0, 22, 8]) and Dungeon ([24, 0, 29, 14]) of maps 46 / 47 - 77 - 100 % of each piece's walls on the page's
      lines. Found by tools/cluebook/tiles.py (each 4 x 4 part of a map searched for over the page: the parts of one
      piece agree on its origin) and psearch.py (a part of a map), checked by pover.py's overlays; the maps' scripts
      read for which loads which map (op 0x21: script 26 -> map 26, 66 -> 66, 65 -> 62 and 63).
- [x] v0.264.1: 0.264.0's kBookCount was one too many (queen.py counted kLayouts' games::Game lines after the books'
      list): cluebook::find read past kBooks (CI's sanitizer caught it; app 0.43.0 shipped with it). The count is now
      the array's own size (sizeof) - maketable.py and queen.py no longer write it.
- [ ] The Dark Queen's left: Hulderfolk Wood (page 15; script 26 loads map 26, 22 x 22 - its walls drawn as trees,
      found by neither the lines nor the darkness; by the walkable shape a fit at c 15 that doesn't hold square for
      square - the book's maze may differ; the walkthrough's in-game points: start 7,5, the Mother of Trees 13,12,
      Tasslehoff 1,6 - to register by in game); (the Tower of Flame's Level 0: done, v0.282.0 - below); the Abyss (page 27): a schematic, not drawn to the map's scale (map 66: the Cage of Fools at 14 - 19, 1 - 5,
      the Antechamber on the long way at 27 - 31) - left to the drawn map; maps 2 (the start) and 24 (no script loads
      it) and 63 not in the book. Blackwater Glade's piece takes in the page's text under its map (its bounding rows).
- [ ] The secret-door rule (play::map_secret: a passable side of a plain wall type, the step script asked) against
      the cluebooks' S-hooks. Found 2026-11-27: the map data can't tell a secret door from a door (both door code 1,
      the same both ways); the look is the wall type's picture. The cluebooks' symbols (Tom, 2026-11-27): a secret door is
      an S laid over the wall line (its upper half one side, its lower half the other); an archway a U turned across
      the line, bisecting it (which way it opens means nothing) - their
      apparent misses were archways (Yulash's type 1, Champions map 80's type 2: arch pictures), their apparent
      wrong ones plain walls the party walks through (Curse map 4's type 4, Champions map 64's type 2: no door in
      the picture) - the engine right there, the cluebook drawing a door. Earlier notes: First look by eye: Curse 11 of its 18 marks on an S-hook (the rest an ordinary door,
      plain walls, two on the map's outer edge), Champions 4 of 6 (2 ordinary doors). The script's own refusals not
      counted in this - the game runs them.
- [x] v0.265.0 (Tom, 2026-12-05): cluebooks and journal scans recognised by their contents (pages moved, parts, saved
      again), every attempt in the scan's log; Steam Gateway's maps white on black (one-ink pictures) put right;
      Flate-wrapped JPEGs read.
- [x] v0.266.0 (Tom, 2026-12-05): the battle map's facts - footprints (a troll 1 x 2), allies, foes the party can't see
      left out, `play::panel_card` (the Aim's facts). Seen through the PortMaster front end (Death Knights' demo fight).
      v0.266.1: Detect Invisibility's caster reveals them, unless asleep / held / paralysed / stunned / blind; v0.266.2
      Faerie Fire's outline too. The sweep's `visible` mode checks each case (Curse, PoolRad, Secret, Darkness,
      Treasures - all right); Champions / Knights / Gateway: its fight from save A doesn't start (FIGHTAT / MAREA to set).
- [ ] Door code 2 (red, "Locked" in the Companion): an ordinary door in the cluebooks (no lock symbol in them).
- [x] (v0.223.0; PM 0.20.0, app 0.10.0) The cluebooks' own map pictures, straightened, the party's arrow on them,
      the areas' names (Cluebook Maps). Maps in the tables: PoolRad 17, Curse 7, Darkness 2, Champions 10, Knights 14,
      Treasures 28 (Steam and GOG - the same scans).
- [x] v0.260.0 (Tom, 2026-12-04, his RG DS: "That should have been done long before I announced the Android release
      on Reddit!"): GOG Secret's and GOG Gateway's books - their own tables (Book::text false), the Steam rows carried
      onto their pages (tools/cluebook/gog.py), the 1-bit pictures read (pdf::Image::bpc / invert); every map named.
- [x] v0.260.1 (Tom, 2026-12-04: "open the cluebook to the right page instead of trying to OCR the contents"): GOG
      Secret / GOG Gateway map keys - Sink::key_page, each map's key page from the Steam book's key places
      (Book::keys_from / key_shift); the Android app opens the player's own book there.
- [ ] Secret's 13 book maps of its big areas (Tom, 2026-12-04: "I count 32"; 18:09: "start on the Crevasses and
      continue until you're finished with the Secret maps"): the Mines' 10 levels, the Ruins of Old Verdigris, the
      Western / Eastern Crevasses. How they work (found 2026-12-04): one 16 x 16 map whose type-5 sides' step scripts
      move the party across it (the square's event code - its index into the tables 9C84 ... 9DB1, which of them by
      0x4C05 / 0x4C6B - gives the next tile square); the place is the script's counters 0x4CFD / 0x4CFE (x wraps at
      99, as the book says) and the book draws the corridors by them, x unwrapped.
      - [x] v0.261.0: the Western Crevasses (GEO3:80, its script 80) - play::big_pos (the counters, the laps counted
        as x crosses 99 <-> 0, every way in at lap 0; a game read there: not known - the front end picks the lap its
        picture draws), a Map row 255 x 92 on the book's page 37 (Steam) / the GOG scan's (carried), make()'s square
        4 px and up for such maps. Found with the play simulator's BIGWALK (every side of every place, the encounters
        marked done - BIGSET; places told apart by BIGKEY's words) and BIGPATH (real steps: the lap checked - 99 -> 0
        and on to [144,82]); tools/cluebook/big.py fits the grid. The walk doesn't reach the north part (from [114,48]):
        the book's own labels 11 - 18 lie on its lines by the same fit.
      - [x] v0.262.0: the Eastern Crevasses (GEO3:82, script 82; the book's page 42, x 265 - 441: its ways in start
        at laps 2 / 3 / 4 - BigArea::ways, from the script's first run) and the Ruins of Old Verdigris (GEO1:32,
        script 32; the centre spread - a walled map, no coordinates printed: registered by the walk's refused sides
        on its drawn walls, every walked square in a drawn room; 84 x 61 places, no wrap; its picture 16 px a square).
      - [x] v0.263.0: the Mines' ten levels (Tom, 21:12: GameBanshee's maps and walking in game). Levels 1 - 8 run on
        GEO2:48 (scripts 49: levels 1 - 4, 50: 5 - 8 - they don't load it: the lift's script 48 does), 9 and 10 on GEO2:49
        (script 51); the level word 0x4C69; each level's lift at counters 50,50. The step script teleports on wall type 1
        through tables picked by 0x4C05 (the level less the script's first) and 0x4C6B. BigArea::level / block - each
        level's drawing its own block (201 - 210) from map_source. Registered by walks from each lift (playsim BIGWALK
        on the right map; checked against GameBanshee's maps): 0.0 - 0.3 px off the drawn corridors, level 2 2 px (its
        west end walks a few strays). GOG Secret (the original printed book) has Mine Level 1's map on Mine Level 3's
        page (as a player found on VOGONS): no row for it there - the drawn map. playsim BIGFOLLOW: a wall-follower
        walk, nothing restored between steps.
      - [ ] The Western Crevasses' north-west: the walk (now with the block words kept - BIGWALK's init_script(true);
        before, every probe cleared 0x4C00-0x4C1F, 0x4C05 with them) reaches it - all the book's events but the exit
        [0,38] and the teleporter [68,27] - and runs up to 3 squares from the book's hand-drawn line there (its own
        labels 12 [133,42], 14 [142,30] on the walked places): a local warp, or the arrow drawn on the nearest line.
- [x] Cluebook gaps: Gateway's Steam pages are pieced from several pictures (strips) - put together;
      Curse's other 9 maps,
      PoolRad's 12, Darkness's quarters, Knights' 5, the Dark Queen's (HLIB) maps.
      [Closed 2026-12-05: superseded - the pieced and part maps were put together 2026-11-28/29 (139 of 199 maps then,
      Secret's big areas v0.261 - v0.263, the Dark Queen's 15 of 20 v0.239.0); what is left is the list below.]
- [x] (v0.228.0) Maps drawn in pieces (Tom, 2026-11-28 19:15 - before the markers): Curse's Tilverton City and Thieves' Guild
      are the halves of one 16 x 16 map (GEO2:1), its Sewers' Sections 1 - 3 the strips of another (GEO2:3, columns
      0-5, 5-10, 10-16); "Curse has several of these partial maps ... figure out which ones go where". Found by
      tools/cluebook/piecefind.py (every strip of a map against each page); a Map row a piece (x0, y0, x1, y1), make()
      puts a map's pieces together into one picture, the margin's numbers the game's own; the name the piece's the
      party is in. Curse: 6 maps from 16 pieces (GEO2:1, 2:3, 3:17 the Pit's two levels, 4:37 Dagger Falls' Dungeon
      and Caverns, 5:50 Haptooth + the Dracolich's cave, 5:51 the Wizard's Tower's five levels) - 13 maps in all.
      Showing a piece alone, larger: not built - the strips are the map's full height (or width), so in the square
      room they come out no larger; only the Tower's small levels would gain (the maximised map serves).
- [x] (v0.229.0) Pieces inside maps already shown (Tom, 2026-11-28 20:45 / 21:55): Curse's Shrine of Bane (Zhentil
      Keep's blank corner, 0-9 x 8-15), the Grand Ruined Temple's Level 2 (Level 1's blank 8 x 8), Oxam's Tower's seven
      levels round the Dagger Falls Dungeon (Level 2's stem at 11-12 x 0-2, apart from its body); every game reviewed
      (tools/cluebook: a table map's squares whose walls the drawing lacks - missing; that region looked for on every
      page; strips of each map left out, every page): Champions' Throtl Temple in Throtl (8-15 x 0-8) and Kernen Base
      in Kernen Square (2-11 x 0-7), Knights' Cekos corner (13-15 x 0-4), PoolRad's Sorcerer's Island Level 3 in Level
      2's map (0-6 x 0-6), Secret's Dungeon Levels 2 and 1 (GEO2:66's halves side by side - a map more).
- [x] (v0.231.0) The rest fixed (Tom, 2026-11-28 23:00: "They need to be right, or the game will appear incomplete /
      hacked together"): Pools of Darkness 2 -> 19 maps (the book's squares are 22 px at 100 dpi, not 20 - found again
      at that size; names from the books' headings, its OCR put right); Secret's Dungeon Levels 3 - 6 (GEO2:65 - each
      level's piece, Level 3's own corner inside Level 4's) and Temple of Tyr; Pool of Radiance's four Valjevo Castle
      quarters, Valhingen Graveyard and Lizard Men Keep; Champions' Jelek, the Temples of Huerzyd and Duerghast, the
      Throtl Catacombs (four pieces on its page); squares a book leaves blank that the game has walls in - the castles'
      mazes, Huerzyd's foot, Kernen's corner, Manshoon's Tower's east - drawn by the engine from the game's own map in
      the book's ink (a table row with page 0; Sink::map gives the engine the game's GEO block).
- [x] (v0.233.0) "Solve those maps!" (Tom, 2026-11-29): 139 -> 153 of the 199 game maps. Drawn unwrapped (Knights'
      Vingaard Keep across the map's edge), as pieces apart on a page (Pools' Tower of Marcus Levels 0 - 11, the
      Overland Minis, Temple of Tyr's four parts, Zhentil Keep + Mulmaster; Secret's Dungeon Levels 10 - 7; PoolRad's
      Valjevo inner tower, Nomad Camp; Champions' Gargath Keep's storeys; Knights' Fun House), Gateway's Port Llast and
      Secomber (the second picture of a spread - Map::pic). Tools: wrapscan / wrapfind (CLUSTER=1) / autominis /
      labelgrids / wallassign / ovp.
- [ ] Cluebook maps not shown (46, reviewed 2026-11-29 with every tool, by eye): wildernesses and overland travel maps
      (PoolRad 3, Treasures 13, Gateway's GEO6 10 - the book has no grid map of them); Curse's town dungeons and ruins
      (the book's are bigger than and unlike the game's 16 x 16 blocks); Pools' Moander (GEO1:52 / 53 - its minis
      matched only weakly, misregistered: left out), Limbo, the Domain, Arcam's Caves, Drow Slavers, GEO1:1; Knights' Temple of Takhisis (Graveyard and Voice Wood: done
      v0.283.0 - they were drawn, the search had missed them; PoolRad's Sorcerer's Island Level 1 and Pools' Cave of the
      Beholder / Descent to the Depths: done v0.284.0).
- [ ] **Portals and stairs** (Tom, 2026-11-30: Champions' Flying Citadel 5,15 E / 8,15 W and Curse's Teshwave ruins
      (GEO6:69) - "the 'one-way doors' you have marked on the map aren't one-way doors, they're effectively
      teleporters/portals to other places on that same 16x16 grid", and so in other maps of the series; the cluebooks
      draw such a map as its real layout - Teshwave 24 x 15, the Citadel's Main Tower, tower levels and Second Citadel
      apart). v0.250.0: `play::map_portal` - each door side's step script run dry (`Vm::probe(.., walk)`: prints
      passed, a menu's first answer - the Citadel's "THERE IS A STAIRWAY HERE. DO YOU WISH TO GO UP?") that sets the
      party's square; its words (up / down / stair) and NEWECL after it (an exit). Found: the Citadel 14 now (more as
      the story opens the towers), Teshwave 56 (29 of them to 0,0 - the engine's step goes there too; to check in
      DOSBox). (1) stairs: done, v0.282.0 (below) - portals that say no stairs a plain door, exits still open; (2) these
      maps' cluebook pictures from their pieces - each region between portals matched on its page (Teshwave's square
      ~17 px at 100 dpi, not 20; one region 0.91, the rest weak - the page's curve: per-region search with the warp);
      the Citadel's 17 tower levels are alike boxes - placed by the stairs' chain (level n's up -> n + 1), the Main
      Tower 0.57 at (610, -111) on page 25.
- [ ] **Developer Mode** (Tom, 2026-11-30; v0.253.0 the engine's part - `play::dev_*`): checked in the playsim
      (DEVTEST): Curse - on, 18 maps listed, the jump to Teshwave 9,10 E, a save refused by the fence, put back
      (7,13 area 2 script 1 as before); PoolRad - on, 22 maps, refused, put back. Open: (the Dark Queen's maps in dev_maps:
      v0.275.0) Secret's area for a block (a file's first area taken); Gateway's common ECL.DAX (the area in hand); No
      Random Encounters skips every fight (scripted ones too) - Tom told; Walk Through Walls not yet walked.
- [ ] **Maps laid out as the cluebooks lay them out** (Tom, 2026-11-30 09:39: "Let's try to lay out the maps the way
      the cluebook has them"; stairs drawn as option A's rungs - up / down; no portal symbol unless the story calls it
      a portal; paired letters only as a fallback). Tools: tools/cluebook/layout (README). **v0.252.0: Teshwave laid
      out** - 15 regions on the book's page 25 (checked by eye); the Map row is the book's 24 x 15 grid, `cluebook::
      Layout` (kLayouts, from layout/rows.json by maketable.py) puts each game square on it; the port draws the arrow
      and its own map by it (PM). Left in Teshwave: the book's 2,7 - 2,8, its east room (21 - 23, 10 - 11) and the
      low room (9 - 14, 12 - 13) - no region fits (the book and the game differ; another page?); g2 and g17 share
      book 5,2 - 5,3. **v0.257.0: the Flying Citadel at the game's places** (Tom: "Game's places") - 13 pieces on page
      25 (pieces_Champions_of_Krynn.json; tools/cluebook regfind-style fits, checked by eye: makemaps' picture beside
      the game's map); the tower levels: three game boxes for all seventeen (script 96's tables 9C13 / 9C2B - the
      stairs' squares - and its level / tower counts 4C05 / 4C06), named "Tower Levels" (one name for every level
      - the table's names don't follow script variables); the 1st Sublevel's corridor 2,0 - 4,0 (the book's 8 - 10,
      row 4; the game's 5,0 not drawn) and the Level 2 box got their grids from a neighbour's fit (piecewarp found too
      few lines: pwarp_Champions_of_Krynn.json, a scratch file - a re-run of piecewarp.py needs the same). The rows
      put into cluebook_tables.cpp by hand from maketable.py's output (a whole re-run differs: Pools of Darkness's
      three added rows, the layouts' place). Next: the other packed maps.
- [x] v0.281.1 **Manshoon's Tower's 17 - 20** placed by the script's own squares (Pools, GEO1:48, script ECL1 block 48 -
      read 2026-12-21): 17 the Gelt's gaze at 5,9 (its events 0x18 - 0x1A, handler 8C1E - the ring's bottom centre, where
      the book prints it on the Third Level; the events also run up the ring's east side, col 8, which the book leaves
      unnumbered), 18 the Lower Chamber's diagram and necklace 5,14 (0x1B / 0x1C, handler 8EFB), 19 the passage 5,13
      (event 0x33 - its stair to 2,14), 20 the Palatial Chamber 2,14 (event 50: "YOU ENTER THE PALATIAL CHAMBER OF
      MANSHOON"). The pictures there are still the Ground Level's (the book draws the Top Level apart): its levels share the map's
      squares as the Flying Citadel's do - the level in its word 0x00A1 ("YOU GO TO LEVEL n"), the stairs events 0x32 -
      0x3A (A6 - 50 an index; their landings the tables 9406 / 9410: 5,13 2,14 5,2 8,8 5,3 13,0 13,6 15,5 15,11 6,0); the
      Gelt (17) the events 0x18 - 0x1A (handler 8C1E - the ring's bottom row 9 cols 3 - 7 and its east side col 8 rows 3 -
      8), the Lower Chamber (18) 0x1B / 0x1C (handler 8EFB: cols 4 - 6, rows 13 - 15; the necklace 5,14), "YOU ENTER THE
      PALATIAL CHAMBER OF MANSHOON" (20) on arriving by event 50. Open: as the Citadel - each level its own block from
      0x00A1 (play::map_source) with the book's level drawings in their places.
- [ ] Exits (Tom 20:14: a shaded square, key word "Exit"): the squares whose step leaves for another map. Tried
      2026-11-27 (branch wip-exits: Vm::probe_exit - the arrival run (entry 1) and a step off the edge (entry 0, 0x7ED5),
      words passed, menus' first answer, PARTYSTRENGTH / the surprise rolls followed; NEWECL / LOAD FILES of another
      map = an exit): it finds none in PoolRad's Slums nor Curse's Tilverton - the way out there is something else
      (PoolRad: the program's own edge handling, map.pool_edge; Curse: to trace which op a known gate runs). Next:
      follow a known exit square's run op by op in the playsim.
- [x] v0.241.0: the maps' keys (the words) for the Dark Queen (tools/cluebook/legend2.py, keys.py; keys_<game>.json).
- [x] v0.242.0: Pools of Darkness's and Champions' keys (the Map Locations layout); their sections not joined to a map
      by name (Pools: Limbo, the Huts, the Way House, Descent to the Depths, the Web Dimension minis, Moander, Cave of
      the Beholder, Dark Phlan; Champions: the two Citadels) to be joined by hand (keys.py MAPS) once their maps are
      known. A few entries still run on into the next (the text layer's number lost at a column's top).
- [x] v0.246.0: Death Knights', Pool of Radiance's and Treasures' keys (Steam editions). Knights' Graveyard,
      Dulcimer, Voice Wood, Shipwreck, Cursed Village and Father of Trees have keys but no map in the table yet.
- [x] v0.247.0: Secret's, Curse's and Gateway's keys (Steam); the GOG books are the same scans and get them too.
- [ ] **Key sections with no map joined - every one has its map in the book** (Tom, 2026-12-22: "Why do you seem to think
      there are map keys without maps? ... The Death Knights Graveyard map is on page 27, the map key for it starts right
      below the map"). Every section is joined to its game map since v0.284.0 (a key shows without a picture). Pictures
      not placed yet (each looked at on its page): Pools' Web Dimension minis (Ruined Temple, Stockade, Ramparts of Lava -
      page 41; the 10 x 10 mazes match no map's walls tried yet - GEO1:39 the likely one, the Web Dimension's overland),
      the Moander minis (Cult of Moander, Entrance to Heart, Ear, Mouth, Brain, Large Wound, Hair, Depression - pages
      57 - 59, GEO1:52: windows too small to search - to place by the game's events), Dark Phlan (page 69: 14 columns;
      script 18 loads GEO1:18, which has no walls); the Dark Queen's Hulderfolk Wood (map 26, 22 x 22 - its key joined,
      its picture not placed). No grid in the book - keys only, joined: the Dark Queen's Abyss, Gateway's Final Combat.
      Markers not placed: the Cave of the Beholder's 18, 29, 30 and Descent's 18 - 20 (drawn in the book's columns past
      the game's 16).
- [ ] The markers (Tom, 2026-11-28): a matrix of our own in this repo - game, map, area name, square, marker number
      (no legend text: the scan reads each numbered entry's words from the player's PDF, as the names; our own short
      wording only for the editions with no text layer). Positions: tools/cluebook/markers.py - the book's own digits
      learnt from the pieces tesseract reads alone, every piece matched against them (Champions' map 80: 26 found,
      about 4 in 5 right - a two-digit number whose second digit touches a line reads as its first); still to do:
      check each map against its legend's numbers, then the matrix, the scan's legend reading, the key views.
      **The design (2026-11-28)**: the matrix holds, per edition and map, each marker's number, its square(s) AND the
      boxes on the book's pages where its entry's words are (page, x0, y0, x1, y1 - positions, no words); the scan
      reads the words inside those boxes from the player's own PDF (pdf::TextReader, as the area names), a fix table
      for misreads. Boxes found by tools/cluebook/legend.py (pdftotext -bbox-layout's blocks in reading order: a
      section's MAP LOCATIONS heading, then entries 1, 2, 3 ...) - first run on Steam Champions: the run-of-the-mill
      sections come out whole (Southern Outpost 26 of its 26+), but the text layer loses or splits numbers ("1 0",
      a lone "0" for 10, a 6 or 7 gone), the map pages' KEY blocks and page numbers get in - so each book's result is
      checked by hand and its gaps put right in the matrix. Then: the front end sends the marker under a tap, the
      app shows its words; the handhelds' Key view (Map > Key > Party). Tom, 2026-11-28 12:39: a phone's map too
      small to read the markers - the app's maximised map (APK 0.15.0) first.
- [ ] Tom, 2026-11-27 20:14 (mock-ups): no legend under the map (Locked / Secret / One-way words gone - the symbols
      say it); an entrance to another area a shaded square, key word "Exit"; markers' numbers in their squares, the key
      a Companion view of its own on a handheld (Map > Key > Party), on Android a tap on a marker its text, elsewhere the
      whole key; the cluebook pictures straightened (the scans curve near the binding), the arrow by that grid.
- [x] (v0.222.3) One-way doors (Tom, 2026-11-27 18:05: NOT "concealed doors" - he misspoke. 19:46: a concealed door is an
      ordinary door hidden by something - a tapestry, a curtain; a secret door is built to blend in. The cluebooks name
      none; the map data can't tell one from a secret door.
      They open from one side only, are often seen only from that side,
      and there is no way back): in the maps, a side passable from one square (door code 1, a few 2 / 3) whose twin
      on the next square is solid (door 0) - Pool 90, Curse 139, Secret 48, Darkness 111, Champions 58, Death
      Knights 46, Gateway 73, Treasures 100 sides (Steam; the map's wrap counted). Drawn (Tom, 2026-11-27 17:58):
      half a normal door on the side it is entered from, an arrow pointing away from the wall on the side it comes
      out - mock-up to Tom first. Codes 2 and 3 stay one red on the map (Tom). 18:05 (Tom): the S turned 90 degrees
      on an up-and-down wall; every door leaves a little wall at each end (the half door shows as half); 18:06 / 18:08
      an archway's wall ends get serifs, a pixel of wall clear of the corner; 18:13 the party arrow balanced (a pixel
      clear of each wall, a two-pixel tip in an even room). Built: viewer.cpp draw_map_grid; the port's panel.cpp. Door codes: 2 locked (Bash by strength, Pick Locks, Knock), 3 a harder lock (Bash only at
      18/91 strength and up, no Pick Locks; Knock - Pool: any magic-user) - rules::bash_door, door_choice.

## Done
- [x] v0.284.0 (Tom, 2026-12-22, "Go ahead. Continue."): the rest of the unjoined key sections, each looked at on its
  page. Pools: the Cave of the Beholder (GEO1:36 - six pieces on pages 65 - 66 placed by the game's squares and its
  scripts' words: the Outer Chambers, the Hall of the Dead at 10,0, the Labyrinth's door 11,4, Arcam's Antechambers, the
  Sentinel Halls, Arcam's Chamber at 12,13; three strips the book leaves blank drawn from the game), Descent to the
  Depths (GEO1:35, page 35 - the drow area), their keys and markers. PoolRad: Sorcerer's Island Level 1 (GEO7:22, pages
  31 - 32 - the game's rows 0 - 7 drawn as the west half, rows 8 - 15 as the east half, column 15 the corridor between them;
  each wall checked by an overlay), its key and markers 1 / 2. Keys joined with no picture: the Dark Queen's Hulderfolk
  Wood (26) and the Abyss (66 - its entry 2 had run into the monster pages: cut to its own box), Gateway's Final Combat
  (GEO6:27). Secret's false section "D. TEMPLE OF TYR" (a heading read twice) folded into the real one.
- [x] v0.283.0 (Tom, 2026-12-22): **the maps whose keys were in the table but not their maps** - the search (findmaps,
  0.5 the bar) had scored them low and they were called "drawn unlike the game's blocks" without anyone looking: the
  Graveyard's low fences are dotted lines, Voice Wood's archways arches, a mini drawn apart from its neighbour.
  **A map the search scores low is looked at on its page before it is called not drawn.** Death Knights (all its 22
  sections now joined): the Graveyard GEO2:64 (page 27), Voice Wood GEO3:82 (page 31), Dulcimer (page 29 - Cerberus's
  map GEO3:80 in script 81: the tables' map 181, `play::map_source` / `cluebook::game_block`, as the Queen's 162; script 81
  checked as Dulcimer by its own words - the lich, the phylactery), and GEO3:83's three quarters: the Shipwreck (page 38
  - its hold and deck drawn a square apart: two pieces), Father of Trees, the Cursed Village (page 39). Section X,
  the Challenge (GEO3:99), is a grid of question marks in the book - the game's own drawn map stays. Pools: the Small
  Set of Huts and the Way House (GEO1:20's last region, the overland minis), Moander's Heart (GEO1:53, page 60); entry
  10 of the heart split from 9 (its "10" read "116"). Each key entry's words read from its boxes and checked; markers
  placed (the reading's, checked on the review picture, and by eye where a number stands against an archway or the
  key was not yet joined). Checked: the pictures with the game's walls over them; EVPART=dulcimer (scripts 80 / 84 ->
  80, 81 -> 181); makemaps reads every new key from the PDF.
- [x] v0.282.0 (Tom, 2026-12-21: "continue on and complete as many of them as you can"): **the Dark Queen's Tower of
  Flame Level 0** - map 62 is Level 0 before the Abyss (script 62) and Level 4 after it (script 65), on the same
  squares: `play::map_source` gives the tables' block 162 in script 62 (Level 0's drawing, page 25, the rest of the
  picture the game's map - `cluebook::game_block` 162 -> 62), 62 in 65; its key (section 13) and markers (overrides
  "like" GEO255_62 without Level 4's rows). Checked: EVPART=queentower (Queen) - script 62 gives 162, 65 gives 62;
  makemaps' picture looked at. **Stairs found where the step script walks the party itself**: a walk probe
  (`Vm::probe(.., true)`) follows Krynn's CALL (the byte-map games' - CALL 2 the step ahead, dry: nothing drawn), so the
  Flying Citadel's ground stairs (5,15 E, 8,15 W) and box B's up stair (10,11 E) are found (14 sides now, every one of
  its stairs); a step that only walks to the next square and says nothing of stairs is no portal (an ordinary door).
  Checked: EVPART=citadel with PORTALDEBUG's list; the port's drawn map (PM 0.78.0's rungs) shot at 1280 x 720 and
  1920 x 1080. tools/cluebook/queen.py: its search's arguments read right. Not done: Champions' / Knights' / Queen's
  every map listed before and after the probe change (PORTALS=1 in behave events lists them; most jumps from a
  fresh party stopped at fights - only a few maps covered, those the same).
- [x] v0.281.0 (Tom, 2026-12-21: "complete all those map functions" - "I thought we were done there!"): **Champions'
  Flying Citadel tower levels, each its own map**. The game plays the seventeen levels in two 2 x 2 boxes of GEO3:96 (A
  9 - 10, 8 - 9; B 9 - 10, 10 - 11) by script 96's counters - the level 0x4C05 (the book's own number), the tower 0x4C06
  (0 west, 1 east, 2 main); box A's stairs lead to B and back (events 9 / 10 in A, 11 / 12 in B; the tables 9C13 /
  9C2B), so the west's and main's even levels are in A, the east's odd ones. `play::map_source` gives block 200 + the
  cluebook's number while the party is in a box (`citadel_block`: the west 2 - 6, the east 8 - 12, the main 14 - 19;
  counters that don't fit the box - the plain map, never a wrong level); the tables have each level's rows
  (tools/cluebook/citadel.py: GEO3:96's pieces with that level's own box drawing - its stairs, its number - and the
  other box drawn from the game's map, `cluebook::game_block`), its markers (overrides.json's "like" / "drop" - table.py)
  and its keys (sections 14 / 15, as GEO3:96). Checked: `behave events` EVPART=citadel (Champions) - every level of
  the three towers climbed by real steps, its box, its counters and its block (19 checks); the dragon breath refusing
  the west's and east's top stairs; past the main's 7th the Wind Captain's Chamber (11, 11) on the plain map;
  makemaps' pictures looked at (each level's drawing in its box).
- [x] 2026-12-21 (Tom: "Prune the stale entries"): taken off - the Places table's "say if a name reads wrong" (the
      cluebooks' area names replaced its names on the Map / Party display), the 480x320 Map / Party Views' questions
      (the battle map with hit points, v0.266.0, replaced that view) and Send Logs' address (kept: every platform sends to
      cyd.classic.games.logs@gmail.com); Buck Rogers marked set aside, as in the PortMaster repo's list.
- [x] v0.280.2 (a player's Send Logs via Tom, 2026-12-21, Champions on an RG351MP: "[ecl 16:8798] opcode 41 passed
  over"): **Champions never gave its scripts' experience awards** - op 0x41 (EXPERIENCE) decoded but had no handler in
  Champions' set, so all 34 of its uses (ECL1-3, 300 to 30,000 points) were
  passed over. Its program does it as Secret's (GAME.OVR 0x4048, the
  dispatch's 0x41 at 0x443F): the amount / the classes held - of its 8, the knight's too (0x40C3) - to each member
  in action, "Congratulations the party gains experience!" / "Congratulations NAME gains experience!" (0x3FF8 /
  0x4024 / 0x4035): `s.xp_award`, `s.xp_classes = 8`, its script words. All nine read for the same gap: the opcodes
  each game's scripts use (tools/devkit/ecl_scan) against the machine's handlers - Pool of Radiance and Curse never use
  0x41; Secret and Gateway had it; Darkness, Death Knights, Treasures and the Dark Queen by their own handler; the only
  other opcode passed over anywhere is 0x1F in Pool / Curse / Secret / Champions, which their originals' dispatch
  passes over too (Secret 0x469C, Champions 0x42EA: no entry). A saved game made before keeps its missed awards (the
  save doesn't say which were missed). Check: `behave events` EVPART=xp on all nine (the award to the party and the
  selected, who gets it by each game's rule; Champions' exact shares, its words, and its ECL1 block 16 award run from
  the game's own script).
- [x] v0.280.1 (a player's report via Tom, 2026-12-16, PoolRad on Android: "Anti magic shell from lizard men
  catacombs still affecting my party. Also one character appears fine but will change to gone for no reason"):
  (1) the area word 0x4BE5 (no spells, no items' Use) was never cleared - PoolRad's keep (ECL8 block 16, the only
  script that sets it) left the party unable to cast anywhere after it. The originals clear it as each script starts,
  with 0x7ED2 / 0x7ED3: the same routine read in PoolRad (GAME.OVR 0x771B), Curse (0x8352), Secret (0x92B8), Gateway
  (0x970E), Champions (0x8CBB); Darkness's, Death Knights' and the Dark Queen's scripts clear their own (set and
  cleared in the same blocks), Treasures' never use it. Seen in the playsim on the player's save: before, Cast at
  the Nomad Camp refused; now the spell list; the keep still forbids (a save made there, loaded again: 1), and leaving
  it for the camp clears it. (2) "gone": the mummy's rot (0x32 / 0x39) on SNORRI and SOLOMON - the original's
  disease ("Rots...", then "Dies rots away" - a week's rest in the playsim took SOLOMON); the Map / Party panel said
  OK for it - now "Diseased" (the Dark Queen's rot too). The cure is the game's: Cure Disease, which the keep's
  no-magic had kept them from casting.
- [x] v0.280.0 (Tom, 2026-12-16 13:36 - his answers): **Fire Shield's zap** - the attacker's magic resistance
  (its own figure or the 15% / 50% effects) against it at the shield's caster's level (Fire Shield puts its level in
  the zap effect's byte, camp and fight; one without - an older save, a creature's own shield - its magic-user
  level, else 11); in every game. **The Dark Queen's item powers use up images** as any hit (the engine already
  did; its original's skip not copied). New Game Fix **Area Spells Hit Images** (all nine): a hostile area spell
  takes every image and still harms the caster (damage and effect paths). **A creature's own magic resistance
  against damage** (Tom, 13:46: "each target the spell effects should be evaluated individually. Do they have magic
  resistance? If so, roll for it then act appropriately. Adjust damage due to saving throws or other resistances"):
  every spell's damage and any magic damage, each target on its own - never the originals' carried affect byte
  (each original's damage-event roll waits on a byte the add-an-affect routine leaves set: Secret 0x87D3, Champions
  0x6B2F, Darkness 0xA7D1, Treasures 0x9E19, Knights 0xBE6B, the Queen 0xB181); the 15% / 50% effects the same.
  No switch. Checked: matrix, every game; X20.
- [x] v0.279.0 (Tom, 2026-12-16: "Continue" - the open items of v0.278.0): **Confusion and Cloudkill against a
  creature's own magic resistance** - every original with that resistance (Secret 0x36036, Darkness 0x31C7E,
  Treasures 0x3B628, Champions 0x3450E, Knights 0x30206, the Queen DQK.EXE 0x7040) leaves those two spells going
  when its roll stops them (only their damage zeroed - the spell's byte kept, else a confused / clouded group would
  lose the spell for the rest): Game Fix **Resist Confusion/Cloudkill** (on: stopped as any spell; off: as
  the originals). The engine had stopped Confusion always and never tested Cloudkill. Checked: matrix (each of the
  six, a 100% resistant victim, saves failed: on untouched, off confused / poisoned). The matrix's Mirror Image
  check brought up to v0.276 - v0.278 (it still expected PoolRad's and Curse's images to take no blows, and the
  Queen's count at the old bits): every game passes. The full behave run's other failures were there before
  (oracle files not made here; Champions' money M1 / M3; Secret's M8 / M9 after the other parts - not alone).
- [x] v0.278.0 (Tom, 2026-12-15: "OK, so you tested it and it works as described? If so, go on with the other
  unfinished items"). v0.277.0's magic resistance had been seen only through the effect routine at 15%:
  - **Magic resistance, every path**: X20 now gives a member each resistance its game has (15% / 50% effects, or the
    record's figure), casters of levels 1 / 11 / 15, against a spell's effect and a damage spell, both ways, 400 tries a
    case - all nine right. Found: **the record's own figure never stopped a damage spell** - every original with one
    calls it from its damage event (6) as well as the effect event (9): Secret GAME.OVR 0x3638F, Darkness 0x31ED9,
    Treasures 0x3B980, Champions 0x346D4, Knights 0x303D8, the Queen DQK.EXE 0x7642 (`Facts::rec_mr`, each game's
    test of which damage). Treasures' never stops the caster's own spell (0x3B5C8 - `Harm::caster`).
  - **Training's Experience**: every original read - Curse GAME.OVR 0x25237, Secret 0x22555, Darkness 0x18B9F, Gateway
    0x2BC01, Treasures 0x1E3CA, Champions 0x25391, Knights 0x19780, the Queen DQK.EXE 0x3F8A0 all cut the experience
    before the refusals and the Yes, as PoolRad's: the switch on every game is right.
  - **Mirror Image**: the Queen's handler (DQK.EXE 0x4E410) is in its blow event 5 - its images take blows (the engine
    had them take none) - and keeps the count in the top three bits (`Facts::mirror_shift` 5; the camp's cast too).
    Curse's, Champions' and Knights' handlers (0x1067F, 0x11674, 0x1C551) take one off the whole byte - the caster's
    level beside the count -, so three images last 42 blows: a Game Fix of its own, **Mirror Image's Count** (X28).
    Knights' images seen both ways now (X21's rig picked a member left out of the second fight).
  - **Script Dice**: the Queen's RANDOM (DQK.EXE 0x320A3) has PoolRad's 0 - 254 and its scripts use RANDOM 255 four
    times (ECL.GLB 46, 50, 63) - the switch covers it (`tools/devkit/ecl_scan.cpp` reads ECL.GLB now). Its DAMAGE has
    its own flags (no PoolRad quirk).
  - **Random Treasure**: 100,000 items each way (X24, TRROUNDS=2000) - the Javelin of Lightning named on (132), its
    broken name off (116); shields 2,412 on / 1,223 off (the 48 / 49 rolls).
  - **Race limits in Modify and the Character Editor**: every game's members (dwarves, elves, half-elves, the Krynn
    races) show their game's table, the adjusted ends included (19 / 17 ...); halflings only in PoolRad's party.
- [x] v0.279.0 (Tom, 2026-12-16: "Continue" - the open items of v0.278.0): **Confusion and Cloudkill against a
  creature's own magic resistance** - every original with that resistance (Secret 0x36036, Darkness 0x31C7E,
  Treasures 0x3B628, Champions 0x3450E, Knights 0x30206, the Queen DQK.EXE 0x7040) leaves those two spells going
  when its roll stops them (only their damage zeroed - the spell's byte kept, else a confused / clouded group would
  lose the spell for the rest): Game Fix **Resist Confusion/Cloudkill** (on: stopped as any spell; off: as
  the originals). The engine had stopped Confusion always and never tested Cloudkill. Checked: matrix (each of the
  six, a 100% resistant victim, saves failed: on untouched, off confused / poisoned). The matrix's Mirror Image
  check brought up to v0.276 - v0.278 (it still expected PoolRad's and Curse's images to take no blows, and the
  Queen's count at the old bits): every game passes. The full behave run's other failures were there before
  (oracle files not made here; Champions' money M1 / M3; Secret's M8 / M9 after the other parts - not alone).
- [x] v0.278.0 (Tom, 2026-12-15: "OK, so you tested it and it works as described? If so, go on with the other
  unfinished items"). v0.277.0's magic resistance had been seen only through the effect routine at 15%:
  - **Magic resistance, every path**: X20 now gives a member each resistance its game has (15% / 50% effects, or the
    record's figure), casters of levels 1 / 11 / 15, against a spell's effect and a damage spell, both ways, 400 tries a
    case - all nine right. Found: **the record's own figure never stopped a damage spell** - every original with one
    calls it from its damage event (6) as well as the effect event (9): Secret GAME.OVR 0x3638F, Darkness 0x31ED9,
    Treasures 0x3B980, Champions 0x346D4, Knights 0x303D8, the Queen DQK.EXE 0x7642 (`Facts::rec_mr`, each game's
    test of which damage). Treasures' never stops the caster's own spell (0x3B5C8 - `Harm::caster`).
  - **Training's Experience**: every original read - Curse GAME.OVR 0x25237, Secret 0x22555, Darkness 0x18B9F, Gateway
    0x2BC01, Treasures 0x1E3CA, Champions 0x25391, Knights 0x19780, the Queen DQK.EXE 0x3F8A0 all cut the experience
    before the refusals and the Yes, as PoolRad's: the switch on every game is right.
  - **Mirror Image**: the Queen's handler (DQK.EXE 0x4E410) is in its blow event 5 - its images take blows (the engine
    had them take none) - and keeps the count in the top three bits (`Facts::mirror_shift` 5; the camp's cast too).
    Curse's, Champions' and Knights' handlers (0x1067F, 0x11674, 0x1C551) take one off the whole byte - the caster's
    level beside the count -, so three images last 42 blows: a Game Fix of its own, **Mirror Image's Count** (X28).
    Knights' images seen both ways now (X21's rig picked a member left out of the second fight).
  - **Script Dice**: the Queen's RANDOM (DQK.EXE 0x320A3) has PoolRad's 0 - 254 and its scripts use RANDOM 255 four
    times (ECL.GLB 46, 50, 63) - the switch covers it (`tools/devkit/ecl_scan.cpp` reads ECL.GLB now). Its DAMAGE has
    its own flags (no PoolRad quirk).
  - **Random Treasure**: 100,000 items each way (X24, TRROUNDS=2000) - the Javelin of Lightning named on (132), its
    broken name off (116); shields 2,412 on / 1,223 off (the 48 / 49 rolls).
  - **Race limits in Modify and the Character Editor**: every game's members (dwarves, elves, half-elves, the Krynn
    races) show their game's table, the adjusted ends included (19 / 17 ...); halflings only in PoolRad's party.
- [ ] A creature's own magic resistance against damage (each original's damage event): it is rolled only while the
  routine's affect byte (Secret 0x87D3, Champions 0x6B2F, Darkness 0xA7D1, Treasures 0x9E19, Knights 0xBE6B, the
  Queen 0xB181) is not 0 - a byte set by the add-an-affect routine (Secret 0x37ECC) and cleared when the roll stops
  one: whatever was added last, carried from earlier (found 2026-12-16). So in the originals whether a Fireball is
  resisted depends on the affect added before it; and Darkness, Treasures and the Queen also roll it against a
  breath or other non-magic damage then. The engine (v0.278.0) rolls it against a spell's magic damage (Secret,
  Champions), any magic damage (Darkness, Treasures, the Queen; Knights magic only) - AD&D's. Copying the carried
  byte, and a switch for it, is Tom's to say.
- [ ] A fire shield's zap (magic, no spell) against a creature with its own magic resistance: Darkness, Treasures,
  Knights and the Queen roll it; the level they take is from Darkness's 0xA7D5 (a spell number set by the caller,
  through 0xEC:0xD4 - an overlay routine not read). Not rolled by the engine.
- [x] v0.277.0 (Tom, 2026-12-15: "did you verify that all of these new fixes work in the games as intended ... And did
  you check all of the other games for the same issues?" - v0.276.0's report had overstated it). Every game's program
  read for each mistake, every switch's effect seen in the game both ways (`behave toggles` X8, X20 - X27 on the
  game files; `behave economy` S1 for Selling a Stack):
  - **Race Adjustments**: Curse (GAME.OVR 0x215F3) and Gateway (0x27DAB) have PoolRad's code - the switch covers them
    now; **Secret** (0x1EA28) never added them either (its race menu's loop variable) - the engine had added them
    always, now by the switch; Treasures (0x1AAF5) was covered but hidden from its menu - shown. Every game but the
    Queen. Each game's creation played both ways (stats held to the race's table, Tom's rule); Modify and the
    Character Editor keep the table (PoolRad played; the rest share the code).
  - **Magic Resistance**: the byte sum is PoolRad's, Curse's, Gateway's, Secret's, Champions', Knights'; Darkness,
    Treasures and the Queen compare a signed word (0x31C55, 0x3B5FF, DQK.EXE 0x701A) - the engine had wrapped
    theirs too: now signed always (`Facts::mr_signed`). PoolRad's fix adds the 5% a level (its sum takes it away).
  - **Mirror Image Blows**: Curse (0x10643) has PoolRad's spells-only test - covered; Champions (0x11634) and Knights
    (0x1C51B) take blows - the engine had not: now always (`Facts::mirror_blows`). The Queen not read (as before).
  - **Haste / Slow on the Sheet**: PoolRad, Curse (0x2796E), Gateway (0x2E2FE) only; Champions' sheet and the
    Secret-type games' movement have it right - the engine had shown them all the wrong way: now right always.
  - **Selling a Stack**: PoolRad, Curse, Gateway, Champions (the economy suite: their programs' /20 for every pile);
    not the Queen (sells by count) - the fix had also reached the Secret-type games' single arrows: kept off them.
  - **Training's Experience**: the engine cut before the Yes in every game; seen both ways in all nine. **The
    originals' order is read only in PoolRad's** - the other eight not set against their programs (open, below).
  - **Random Treasure / Extra Healing's Name / Bracers AC 2**: PoolRad's own (Curse's and Gateway's rows name their
    potions right, no blanks; their bracers named AC 2 are +8 - the game files scanned). The Javelin of Lightning
    and the 48 / 49 shield not met in 3,000 items each way.
  - **Giants vs Dwarves, Gnomes**: PoolRad's name rule only (the others test flags; Secret's has its own switch).
  - **Script Dice / Script Damage Flags**: every DAX game's scripts scanned (`tools/devkit/ecl_scan.cpp`): one RANDOM
    255 in all (PoolRad ECL3 block 0, a 25-in-255 chance), no DAMAGE with bit 6 / 5 and not 7 in any - the second
    changes nothing a shipped script does. The Queen's scripts not scanned.
- [x] v0.276.0 (Tom, 2026-12-14: "I'd like a fix switch for each candidate ... For the treasure quirks, one switch
  will cover all four"; the twelve we already do right: no switch - "let's not write code to break things we already
  deliberately fixed"): poolrad-decomp's PoolRad mistakes we copied, each a Game Fix (on by default; As Original
  off): Race Adjustments now PoolRad's too (dwarves Con +1 Cha -1, elves Dex +1 Con -1, halflings Str -1 Dex +1,
  half-orcs Str +1 Con +1 Cha -2); **Magic Resistance** (every game: the level's sum kept to 0 - 100, not a byte -
  a 1st level caster against 15% was always resisted); **Mirror Image Blows** (PoolRad: a blow takes an image,
  d(images + 1) over 1); **Giants vs Dwarves, Gnomes** (PoolRad: the attacker's own name, not its target's);
  **Training's Experience** (every game: the cut to one under the next level waits for the Yes); **Haste / Slow on
  the Sheet** (the DAX games: haste doubles, slow halves); **Selling a Stack** (PoolRad, Curse, Champions, Gateway,
  the Dark Queen: a pile its count times, arrows / quarrels a twentieth at any count); **Random Treasure** (PoolRad:
  the wand d3, the potion d10, the Javelin of Lightning's row, a second 48 / 49 a shield); **Extra Healing's Name**;
  **Bracers AC 2** (PoolRad's shaman: AC 2, not the data's AC 4); **Script Dice** (RAND 255: 0 - 255); **Script
  Damage Flags** (DAMAGE without bit 7: bit 6 every member, bit 5 no roll, the low five the hits). Found on the way:
  PoolRad's own Mirror Image read its images from the wrong nibble in a fight (`mirror_plain` now set for Pool - no
  switch, the original's camp cast had it right). The fixes are a `rules::FixSet` now (67 of them). Tested: host
  checks of each fix both ways but Mirror Image Blows, Training's Experience, Haste / Slow on the Sheet and Bracers
  AC 2 (built and read, not run); PM's smoke test and play_test.py on PoolRad (Steam) with every fix on.
  The audit itself, kept:
  **Tom: PoolRad set against poolrad-decomp - which to change** (Tom, 2026-12-14: "do not change any of our code
      yet"; the audit 2026-12-14). github.com/episcopus/poolrad-decomp: SSI's DOS 1.3 decompiled byte for byte into
      Turbo Pascal, a C translation, a whitepaper, 31 patches of the original's bugs (`fixes/`). **Its licence covers
      the project's tools and its C host only; the decompiled program (`src/`, `c/game/`) is SSI's - read it as a
      reference, never copy it or its tables into our repos** (as the original program itself). Steam's PoolRad: the
      DAX files and START.EXE the same bytes as its 1.3; GAME.OVR the same size, not the same bytes (what Steam
      changed not known - the project doesn't ship the file). The 31 against our engine (code read; not played):
      - **We do the original's mistake, no switch** (Game Fix candidates): racial ability adjustments never added
        (create.cpp race_adj: nothing for Pool / Curse; kFixRaceAdj covers Darkness, Champions, Knights); magic
        resistance wraps above level 11 (combat.cpp `chance`, every game - their note says Curse's own is signed and
        clamped, so ours may be wrong for Curse too); Mirror Image never takes a weapon blow (Pool / Curse: spells
        only); the dwarves' / gnomes' -4 against giants tests the defender's target's name; Training takes the
        experience before the hall's check and the Yes (play.cpp train_character); the sheet's movement shows haste
        halved and slow doubled (play.cpp, three sheets); every stack sells for a twentieth (rules::sell_value), and a
        halved pile of arrows keeps the bundle's value - single arrows sell for twenty times; random treasure: the
        wand's d3 + 1 (the Wand of Lightning never, a 4 blank), the potion's d11 (11 blank), the javelin's 5 the
        straddling row 0x90 ("of"), a second d100 of 48 / 49 the last type again (treasure.cpp, kPoolPicks); the
        random Extra Healing potion's words (the same row); the shaman's Bracers AC 2 +6 (AC 4, the data's); RAND 255
        rolls 0 - 254; DAMAGE without bit 7 counts bits 6 / 5 as hits (no shipped script).
      - **Covered by a switch already**: Magic Missile (AD&D rule), Protection from Evil's -2 (AD&D rule), FINDSPELL
        (Who Has It Memorized - ours doesn't wipe the first member's spell byte the original does), PASSTIME (Script
        Clock).
      - **Ours already does the right thing - so As Original isn't the original here**: Dispel Magic every target (Pool,
        in a fight and in camp; the other games keep the first target's), the diagonal step's cost tested before the
        parting shots, a magic-user with nothing left to learn (no byte written), scribing from several scrolls,
        Appraise's Enter (the highlighted word) and Keep with no items, an overloaded character's coin room (0), traded
        coins' weight, ROB's item chance (its third operand), Bash at Strength 19 and up (a later game's odds), Quick
        with darts beside a foe (another weapon, the turn over - no hang), the location line after a script's move
        (drawn with the panel - not seen in play).
      - **Not ours to have**: the 8-body table, the Add Character menu's unset locals, the menus' memory leaks, the
        clock's Word minutes (DOS timing).
- [x] v0.275.8 (Tom, 2026-12-12 22:20: in the Ruins of Old Verdigris "the green arrow on the map got out of sync with
  my facing. Then later it seemed to re-sync"): Secret's big areas are a few 16 x 16 blocks, some laid turned (90 or
  180 degrees) in the world the book draws - a step the game takes west there moves the script's counters east. The
  arrow's place came from the counters (right), its facing from the game's (the block's). `play::map_dir()`: the
  game's facing turned by the block's turn, learnt at each step from the way the counters moved (`big_track`). Checked
  with the playsim's BIGFOLLOW (BIGHAND, BIGDIR added; its line shows the facing and mapdir): two walks of the Ruins,
  234 steps - the turn 0, 90 and 180 degrees met, every step's way equal to mapdir (it had been 152 of 234). Not
  known until the first step: a game read in a turned block, or the first square after the way in.
- [x] v0.275.7 (Tom, 2026-12-12 20:51 / 20:53): Strength's + dark at the top though the in-use Strength is apart from
  the member's own (Demeltina at 18/50 - a game step had counted any byte changed); Most Hit Points the rulebook's
  figure alone (Florentz, Cleric 8, CON 18: 80, was 90 - Secret's two dice at 1st level; rangers / monks two). Checked
  in the playsim on GOG Secret's save B, every member, and with EDITREC (an in-use Strength set apart).
- [x] v0.275.6 (Tom, 2026-12-12, Secret's Character Editor): the most hit points up to the rulebook's figure when it is
  more than the game's training (`create::hp_rule_most` - an 18-Constitution F6 / M7 / T7: 60, was 55); `EditField`
  `can_up` / `can_down` (Strength 18/xx's + lit while the xx can go up - checked: a female paladin's stops at 18/50,
  the + dark there); Rings / cloaks of protection's magic bonus editable (item types with their armour class in the
  plus - Secret's 58, 59, 76, 92, 93); `edit_spell_heading` and the spells by class then level. Checked in the
  playsim (EDITTEST, EDITTYPES) on GOG Secret's save B; a hold-to-repeat on the - / + is the front ends' (PM, app).
- [x] v0.275.5 (Tom, 2026-12-12: "review all of Secret's maps and make sure they are correct and working properly,
  including the markers"). Every map of both editions (Steam's book; GOG's in Tom's two-part upload) measured against
  the game: the small maps by the game's own walls over the cut picture (the shift that puts them on the book's dark
  lines, by halves - a shift and a scale), the Mines by the playsim's walk from each lift (BIGWALK, BIGSET
  4C69 = level, 4C05 = level less the script's first) - the share of walked squares whose middle is on a drawn
  corridor, its plateau's middle; Levels 9 / 10 (the walk doesn't start on GEO2:49 - a fight on loading, opcode CC)
  by the M ring (the lift, counters 50,50 on every level). **Grids corrected**, both editions: the Castle Entrance
  (0.3 of a square), Dungeon Level 1 (0.25), Black Circle HQ, Dungeon Level 2 (Steam), the Drider Base, the Middle
  Level (0.03 - 0.1), the ten Mine levels (up to 0.48: their corridors drawn half a square off the grid). After:
  every small map within 0.06, every walked Mine level within 0.08. **Markers**: the Castle Entrance's read off the
  old picture - 34 squares beside the numbers dropped (the found readings carried to the new grid, table.py's rule
  again); Dungeon Level 1 (61, 66); the Sanctum's 7 (14,12); the Frost Giant Village's second 29 room and its 27's
  second square; **the Mines' 120** (rings found by shape, read with their labels by eye, each on the nearest drawn /
  walked square) - **letter markers** (B, C, J, M, U: Marker::number 1000 + the capital, `kLetterMark`; the front ends
  match a one-letter label). **Keys**: Mine Level 1's 12-17 ran on into a false "18" (its "and 18 gems") - joined; Mine
  Level 10's section (101 - 106, 112) the reading had missed - added; two OCR fixes. **Names**: GEO1:34 had none -
  "Black Circle Headquarters" (both editions). Not placed, said so: the Temple of Tyr's 1 (on the page's approach
  drawing, in the Ruins' counters 47 - 57 - not on the temple's map); Level 10's "D" (no key entry); the Eastern
  Crevasses' 1 / 2 stay at the book's printed coordinates (its drawing has them 7 squares east).
- [x] v0.275.4 (Tom, 2026-12-12: "In Secret, in the Ruins of Old Verdigris ... the party should appear on map marker 1.
  Also in the legend map display the markers are all messed up ... the map does not zoom out"): **the Ruins' markers
  read by eye** - all 17 of the key's numbers on 38 squares (the two the reading had found were wrong: a 2 and a 4
  read on the wrong squares - overrides.json `del`); a number printed in a 2 x 2 room (3, 12) lights its four squares,
  11 the two it straddles. **The Western (23) and Eastern (16) Crevasses' markers** from their keys' own coordinates
  - the game's counters, the squares big_pos puts the party on (BigArea dx / dy) - seen on the pictures: each on its
  corridor where the book's pointer lands, but the Eastern Crevasses' 1 and 2 ([265,85], [270,83]) about 7 squares
  west of the drawn corridor's start - the book's drawing and its printed coordinates disagree there (the arrow is
  as far off there: the counters are the game's). The party's square on arriving from New Verdigris: counters 0,15
  = u 2, v 16 = marker 1 (playsim BIGPATH) - the grid and BigArea right; the arrow's offset was the PortMaster front
  end's (its v0.72.4). The Mines' ten levels' markers: done v0.275.5 (letters as 1000 + the capital).
- [x] v0.275.3 (Tom, 2026-12-12: "the save slot and load slot preview does not show inside the game display as
  originally intended. It replaces the current party's display"): Save Slot Info draws the slot's party in the game
  screen's right half always; the Map / Party display (boards' panel, the port's, the app's) keeps the party in play
  and the current map - `panel_member` / `panel_icon` / `map()` / `pos_*` no longer follow the slot; the save's map
  is no longer read; `set_side_panel` does nothing. Seen through the port at 1280 x 720 (PoolRad, slots A and J:
  the slot's 3 / 6 members in the game screen, the panel's 3 and the Slums map unchanged).
- [x] v0.275.2 (a player's report via Tom, 2026-12-11: Secret on a Batlexp G350 - "cast detect magic in the loot screen
  ... moved to the encamp screen and the game locks itself when trying to leave"): (1) Esc on View Character's Spells
  list (the PortMaster port's B) took the list for the camp's and opened the camp's Magic menu - from a treasure the
  party then stood at the exploring menu unable to move (every game; `back_from_magic` now goes back to View, as the
  list's Exit); (2) Secret's treasure menu had no Detect (its profile lacked `items.detect`; GAME.OVR has
  " Detect Exit") - and so camp-cast Detect Magic never put "* " on magic items there either: now effect 5, spells
  5 / 0x0B / 0x4D, as Curse's. Both seen by the port's buttons on a Secret save (before: stuck, walking 0; after:
  back to View, Detect casts, "* Shield", "* Broad Sword" in Take).
- [x] v0.275.1: a settings file written before Faerie Fire keeps it off under Original Games (every rule off there -
      the boards' settings load; the PortMaster port's own the same, PM 0.72.0).
- [x] v0.275.0 (Tom, 2026-12-11: "take care of those as well as the ones you listed as yours"):
      **Steam / GOG Treasures' Quick Reference Card opens** (`pdf::open_large` - its xref's "trailer<<" has no space
      after the word; every other PDF in hand reads as before, 62 files). **Developer Mode lists the Dark Queen's maps**
      (`dev_maps`: ECL.GLB's scripts that load a map, geo_file 0xFF = GEO.GLB - 26 scripts; playsim DEVTEST from
      script 22: the jump to script 54 3,3, the save refused, put back as before). **Champions' and Death Knights'
      gods' Bless (105) skips anyone an enemy stands next to, as Bless does** - Champions' filter (GAME.OVR 0x2FA8B)
      asks for spell 1 or 0x69, Death Knights' (0x2B91E) for none (its one caller is the handler 1 and 105 share);
      Curse, Secret, Darkness, Treasures ask for 1 only (read, not played). **AD&D 1E Rules: Faerie Fire** (a new
      switch, the last of the list, on as every rule is): an outlined invisible target loses the -4 to hit it
      (Secret, Darkness, Treasures; host test: 183 hits with it, 103 without, of 400 alike rolls). **Treasures'
      pictures' own colour cycling** - each picture block names its range after its EGA nibbles (1, first, count,
      speed; GAME.OVR's loader 0x4693E, started for every PIC and BIGPIC, never a SPRIT - 0x46EA0 / 0x47180), the
      tick as Darkness's (Treasures' 0x4720D is the same routine): PIC 130's crown 184 - 191 every 22, 15 PICs and
      BIGPIC 241 - 245 in all; playsim PICTURE=130 PICCYCLE (colour 184 turns). The speed's unit taken as
      Darkness's (its timer routine not read) - not compared in DOSBox.
      Left as they were (not reproduced, nothing to go on): Curse's Shadowdale save in script 81; fightfuzz Curse
      seed 11's R10. GOG's Dark Queen journal (the port's TODO had it open): done in v0.265.1.
- [x] v0.274.3: v0.274.2's `pick` renamed `mu_pick` (it clashed with the sweep's own `pick` - CI's tests red).
- [x] v0.274.2 (Tom, 2026-12-08: "In Treasures, my magic-user is not getting new spells when I level up with the
      cheat trainer"): **a new Treasures magic-user was given Darkness's book** - every magic-user spell of levels 1 - 3
      (profile `mu_all_levels = 3`, copied from Darkness) - so training, which offers only spells not yet known, had
      nothing to offer until the 4th level's slots (training itself was right: one pick a new magic-user level, as
      GAME.OVR 0x1E6E7). Treasures' own routine (GAME.OVR 0x1BA04, at a new character's save 0x1B933 and Modify's
      Keep 0x1CBA8 - the magic-user's book cleared first, 0x1BD25): spell 18 always, then for each level 1 - 3 the
      player CHOOSES four for every three slots (0x1B97A: slots x 4 / 3), "N level L spells remain" over the list
      while more than one is left (0x2F5F3), no Exit; the 4th - 7th levels' fixed lists and the 9th's every spell as
      Darkness's. Darkness's own (0x162CE) does give every spell of levels 1 - 3 - unchanged. Now: `Facts::mu_choose`
      / `mu_given`, `create::choose_count`, play.cpp's `Pick` (`pick_start` from `save_new` and `end_modify`; the list
      in `draw_spells` with `pick_count_line`; `learn_tap`). Set against the original in DOSBox (a new human
      magic-user: 5 of the 1st level, 2 of the 2nd, 1 of the 3rd; an elf fighter/magic-user: 4 and 2): the same
      counts, lists and words, the saved book the same shape (18 + 5 + 2 + 1). Through the port's buttons: a new
      magic-user's choosing and save; the Trainer's Modify - Keep on a member (its spells chosen again); training
      with a chosen book: a spell offered at every magic-user level (the playsim's TRAINBOOKLIST). A character made
      before this keeps its full book (training offers again from its 4th-level slots on; Modify - Keep chooses
      anew). Highlight: the original's list opens on its last spell, ours on the first (the engine's rule).
- [x] v0.274.1 (Tom, 2026-12-08, Treasures: "the scripted event where Siulajia is fighting the dark haired sorceress,
      and they end up looking the same, what the party does next did not work properly ... attempting to cast Dispel
      Magic"): played in DOSBox (the GOG original, a save at 11,2 made by the engine) and in the playsim, every way -
      Attack (the party hesitates, the menu again), Leave (back to 11,2; a step in: "still standing here"), Cast then
      a step away ("You can't seem to get by.", then the scene again), Cast then Detect Magic from the exploring menu
      ("'It's the woman on the right!' yells NAME" when the list is left), Cast then Dispel Magic (the change, "Guards!
      Guards!", the fight), the list left empty by the last spell (the scene at once), Exit at "Cast Spell on whom" (the
      spell kept), a spell not on the scene's list (the two women again), and Dispel Magic from the camp. **Wrong in
      the engine, now as the original**: (1) **the camp's Cast** (Encamp - Magic - Cast): leaving the list ran the
      scene at once over the spell list's screen (its heading, no frame or party); the original breaks the camp to the
      exploring screen - the 3D view, no text - and the scene comes with the next Look or step (GAME.OVR 0x14765 /
      0x12B37 leave with flag 0x703E; only the exploring menu's Cast runs it at once, 0xEC11); (2) **"Guards! Guards!"**
      showed the 3D view, not the sorceress: SETUP MONSTER FF 0 FF under it - in Darkness, Treasures and Death Knights
      sprite 0xFF is no sprite (the view not drawn again), picture 0xFF none, and with no sprite the picture at any
      distance (their encounter show, Darkness GAME.OVR 0x6A58, Treasures 0x7858, Death Knights 0x70B8; OpSet::enc_none
      - the Dark Queen's not read, kept as before); (3) **"Cast Spell on whom" from the exploring menu** had an empty
      view box where the original shows the 3D view. The rest already matched. Checked: the playsim's runs of every way
      above (snapshots looked at), the DOSBox shots of the same, host tests (test_dax: enc_none), Death Knights' events
      sweep (15 problems before and after - long fights), monkey runs in Treasures and Darkness (0 problems). Seen on
      the way, the original's quirk kept: a detection / dispel spell cast anywhere BEFORE the scene (0x4A holds the
      last spell cast) gives the reveal on the first step in.
- [x] v0.273.3 (Tom, 2026-12-08: "review the armor class and to hit system ... the cheats, like stacking bonuses, and
      above-18 stats, and magical weapons ... not exceeding some internal limit and rolling over"): **armour class and
      to-hit reviewed - nothing wraps.** `rules::recalc` sums in int and stores the record's 60-based bytes (AC
      0x19A / 0x19B, to-hit 0x199, damage 0x1A2); a fight reads the to-hit and damage bytes signed, AC unsigned, the roll
      log's `need` int8. The most the editor and cheats reach - Str / Dex / Con 25, the last level, +5 armour / shield /
      weapon (the editor's plus stops at the last the game can name), rings / cloaks / belts with Stacked AC Bonuses -
      is AC about -18 (byte 78 of 255) and a to-hit byte about 69 (of 127): far from either edge; the weakest (every
      plus -5, Str / Dex 3) a damage bonus of -4 (byte 252), read back as -4. Checked: the playsim's new ACMAX
      (tools/devkit/ac_all.sh max / min / nostack, ac_check.py) in all nine games - the member built through the
      Character Editor, the game's fight with every to-hit roll by or against them: the modifiers = the to-hit byte,
      the number needed = the target's AC byte, hit / miss by the d20 rule, hit points lost = the damage rolled; every
      difference a named rule (a dwarf against orcs, Darkness' dragon fear, Protection from Evil, Displacement, a
      missile's range, Gateway's script +2 for the party). Stacked AC: Darkness -16 / -14 without, Treasures -14 / -12,
      Gateway -18 / -16 (a ring of protection with magic armour). **Found and fixed: the Character Editor's catalogue
      in Darkness, Treasures and Death Knights held misread items** ("13 Club Long Sword" - a weapon of no dice -,
      "88 Club Leather Armors", "81 Daggers" ...): ITEM0.DAX's block 1 (the item rows, ed_cat_rows') was read a
      second time as 63-byte records, and Darkness' / Treasures' MONnITM rows (17 bytes) as records too. Now rows read
      as rows, the rows block once, a type past the table refused; "ICT3" makes every old catalogue anew (Darkness 285
      -> 260 items, Treasures 280 -> 252, Death Knights 107 -> 98 - and Darkness gains the monsters' real items:
      Bastard Sword +4, Cloak Of Prot +1, Silver Long Sword +3 ...); the six other games' catalogues the same.
- [x] v0.273.1 (Tom, 2026-12-08, Treasures, the Driders at Llorkh's marker 19: "when a creature or party member
      dies, the grey floor square they were on turns into a wall square. Specifically a corner wall"): **a fallen
      member's body was drawn as a wall** - the engine laid Curse's body ground 0x1F everywhere and drew every ground
      by its table's picture byte; in Darkness, Treasures, Death Knights and the Dark Queen the grounds 0x1B / 0x1C -
      0x1F (the knives, the two clouds, a stoned body, a body) are drawn as the ground under them with a COMSPR
      picture over it (their field squares' routine - Darkness GAME.OVR 0x3E5FF, Treasures 0x49A96, Death Knights
      0x3B92C: the picture byte is the COMSPR block), so 0x1F's 0x15 was DUNGCOM's frame 21 - the corner wall
      (WILDCOM's rocks outdoors). **Also found the same way**: their Stinking Cloud / Cloudkill / Blade Barrier squares
      were wall pieces too; Death Knights' Stinking Cloud was laid as 0x1E (its own is 0x1D - GAME.OVR 0x2C5C3; 0x1E
      is its stoned body); Secret's bodies were never seen - its body is 0x1E (0x1C stoned, GAME.OVR 0x427DD / 0xFF10;
      its 0x1F is past its table's end) and its clouds / bodies are DUNGCOM frames 25-29, which the fight never read
      (the 25 first only). Now: `combat::Facts` body_ground / stone_body / stone_at_place / gone_no_body (Darkness and
      Treasures: a stoned member 0x1E, a gone one none) / overlays, `combat::body_ground` / `is_body` /
      `ground_drawn`, play_fight.inc `draw_square` + `over_pic` (COMSPR read when first needed). Monsters and allies
      leave no body - as the originals (their fall routines lay one for party members only). Checked: playsim fights
      with page shots (BODIES=1 logs each body's square) - Treasures (save A, 9C1D: body, stinking cloud), Darkness
      (85BB), Death Knights (8621, outdoors), Secret (8923), the Dark Queen (8C11): bodies and clouds drawn over the
      floor; fightfuzz in those four DAX games: no rule broken; host test (test_dax). Not read: the Dark Queen's fall
      routine (its stoned / gone bodies - Darkness's taken); PoolRad, Curse, Gateway and Champions draw their RANDCOM
      bodies as before (their tables' pictures are tiles there).
- [x] v0.266.3 (Tom, 2026-12-05, the PortMaster session; his Thor and a second device, app 0.47.0 / 0.48.2: "my
      devices don't detect the Secret cluebook anymore"): **the real Steam Secret cluebook not recognised** - its file
      (21,706,872 bytes, Acrobat Paper Capture, pages 3227 x 2501 at 300 dpi) is the book the Steam table was made from,
      but the Project's copy was one Tom had shrunk to upload (8,192,620 bytes, 1398 x 1084). The check's small grey
      page kept the DARKEST pixel of each s x s block (s = the picture's long side / 900): s 1 on the shrunk copy, 3
      on the real one, where the darkest of nine picks up the scan's grain - the page goes grey, the walls stop
      standing out ("its maps aren't where that edition has them (-0.02)"). Now the block's mean. Checked with
      tools/cluebook/makemaps.cpp on all 19 cluebooks in hand (both releases of the nine games, GOG Secret's parts,
      the shrunk copy and the real file): the real file now 25 maps - the shrunk copy's 25 - every other book's lines
      the same as before, to the pixel size. Host tests all pass.

- [x] v0.265.1 (Tom, 2026-12-05): **GOG's Dark Queen journal has a picture table** (make_table.py queen, every entry
      checked by eye against the scan: 67 entries - the book has no 13 -, the maps 12 Shards / 25 Lairs / 64 Naulidis
      whole and marked, 52's list a picture, 68 ending before the Tables, the Introduction the General's letter) and
      **Steam Treasures' entry 42 its heading "THE GUARD'S NOTE"** (journal_fixes). kRevision 4: every journal made
      again at the next scan (the port's kScanTag is the PortMaster session's to bump with the pin).
- [x] v0.264.7 (Tom, 2026-12-05): **"SEARCH" / "CAMPING" on the status line where the square isn't shown** (Curse's
      Tilverton Sewers: Search showed nothing) - the originals print the word after the facing and the time there too
      (DOSBox: Curse both words in the sewers, PoolRad's CAMPING in the nomads' hut); was PoolRad's CAMPING only.
- [x] v0.264.6 (the PortMaster session, 2026-12-05): **a Steam journal entry cut short is finished from the book** -
      the Gold Box Companion's Game.dat stops mid-sentence in three entries (Curse 51 "... Fzoul Chembryl has cap-",
      several sentences lost; PoolRad 16 and Death Knights 18 their last words); make_gbc's `gbc_finish` takes the
      rest from the PDF's own section of the entry when the entry's last words are in it (fewer words when the book
      words them a little differently - PoolRad's comma). kRevision 3: journals made anew at the next scan. Test:
      test_dax's typeset part (fails without it). Found with the port's `jlist -check` (every text entry, both
      releases); nothing else changed. Seen there too, left: GOG's Dark Queen journal is its PDF's OCR text (no
      picture table): the maps 12 / 25 / 64 are their headings alone, 52 / 68 OCR slips, journal_fixes keyed to
      Steam's Game.dat only - open below.
- [x] v0.264.5 (the PortMaster session, 2026-12-05): **the Character Editor's Add Item through `rules::add_item`** - it
      copied the catalogue's record in raw, so Magic Items' Flame Tongue (and Auto-Identify) never applied to an item
      it gave: PoolRad's sword stayed the original's +2 with the rule on. Seen through the port: given by the editor,
      readied - rule on "Long Sword +1 Flame Tongue", Damage 1d8+2; off "+2", 1d8+3.

- [x] v0.264.4 (the PortMaster session, 2026-12-05): **Restoration with Disable Race Level Limits on** - its own race
      limits (`restore_limited`, the original's routine) held with the cheat on, so a character the cheat had taken
      past its limit, drained, couldn't be restored past it. Now the cheat takes those away too. test_dax: a dwarf
      fighter drained to 7 (Strength 16) - 7 with the cheat off, 8 on (the check fails on 0.264.3).

- [x] v0.264.3 (the PortMaster session, 2026-12-05): **`play::titles()` true during Darkness's intro movie** too
      (CONTROL.EXE's "vace INTRO" before the titles) - the port's Map / Party panel stood beside the SSI logo and
      the story on a 16:9 screen (Tom's rule: nothing beside the title screens). Only the port and the app call it.
      Seen through the port at 1280 x 720: centred, nothing beside it, the panel back at the party menu.

### Closed in the review of 2026-12-05
- [x] Death Knights play-through (started 2026-11-23; the Project's claude/playthrough_knights.md): the Champions
      winners imported; Gargath outpost done (the commander, the burial, the patrol, Ayn, the dread wolf and the
      snakes - Charm Snakes cast by the script's question), out by the west gate onto the overland. Kalaman (the bazaar's
      ambush: the party trained to 10th by the Trainer first), Vingaard (the dream merchant, Sir Thom's dream), the
      High Clerist's Tower, the Dragon Pit, Vingaard's second trail (10 red doors to 11,15), Kalaman's second visit,
      Cerberus, its graveyard and the crypt under it. Engine faults found: v0.214.4, v0.214.5, v0.214.6, v0.214.7.
      [Closed: Ending reached 2026-11-24 (the Project's claude/playthrough_knights.md, steps 11-12): Soth's fight won by WINFIGHT after the party lost it on every seed on Quick, then the Rod's ending and the council at the High Clerist's Tower - the original's script has no end program after it. Ticked in the TODO review of 2026-12-05.]
- [x] SPEC 12 wants a line for Training Every Class (SPEC 6 has it); the CYD Project copy of SPEC / TODO: the CYD session syncs.
      [Closed: SPEC 12's training sentence corrected (it still said one class a hall in seven games) and Training Every Class named there - 2026-12-05.]
- [x] **Character Editor in the PortMaster and Android repos** (Tom, 2026-11-29: step 3 the PortMaster chat's, step 4
      the Android chat's): their pages on play::edit_* (docs/character_editor.md), and their scans calling
      play::prepare_game for every game found (v0.245.0, Tom OK'd: the item catalogue and Secret's save folder made
      by the scan, nothing on demand; play::game_prepared for a folder scanned before).
      v0.248.0: `edit_choice_word` (a Choice field's words for a front end's list - the Android app's Condition
      drop-down, PM 0.37.0 / app 0.27.0: the Android page built; PortMaster's 0.35.0).
      [Closed: Both built: the PortMaster page (PM 0.35.0) and the Android page (app 0.27.0, PM 0.37.0); their scans call play::prepare_game (PM's PMPREP mark). Checked in the PM repo's main.cpp, 2026-12-05.]
- [x] v0.210.8 (Tom, 2026-11-18: "Check the other games spells and memorizations. Don't leave anything
      out."). Every game's memorize screens run side by side in DOSBox and the engine (save A with the
      memorized spells cleared, every caster: lists, counts, Next / Prev, the list before memorizing, the
      question, Rest). Fixed: (1) the Dark Queen's god-given spells couldn't be memorized at all - now a
      cleric's (god 4 three, god 6 none, else one, DQK.EXE 0x44AD8), on a "Special :" line after Magic-User;
      its question "spells OK? Keep Exit" (was Yes No); (2) a special's rest time: Champions / Death Knights
      count it as 1st level, the Dark Queen by its own table (57 4th, 59 2nd, 61 3rd, else 1st - DQK 0x6CC9;
      DOSBox 6:45 / 4:15) - it was 0, so Rest did nothing for a special alone; (3) Next goes no further than the
      last full page and Prev shows only past the list's first heading, every game (DOSBox: Curse, Darkness,
      Treasures, Champions - the last page was a lone line before); (4) Curse, Secret, Gateway, Champions: the
      list to memorize first with Exit alone, joined "*SLEEP (3)", then "Memorize these spells?" in yellow
      (PoolRad's unjoined, as its original); Darkness / Treasures: "spells OK? Keep Exit" as Death Knights';
      (5) Curse's memorize window: the bar at row 16, the name on row 18, "can memorize:" under it; Secret's
      bar at row 16; (6) Curse's camp: its picture (PIC 29) and "The party makes camp..." (the word's address
      was 4 bytes off), its treasure picture PIC 1 (coab's LoadPic, as PoolRad's); Gateway's camp words too.
      Same as the originals already: every caster's spell list and counts in all nine games (PoolRad 4,
      Curse 3, Secret 2, Darkness 5, Gateway 2, Treasures 4, Champions 2, Death Knights 3, Queen 5 casters),
      Rest memorizes in all nine. Differences left on purpose: the highlight starts on a list's first spell
      (the originals' last - SPEC 12). Claude, open: the Dark Queen's spell lists scroll a line at a time with
      a scroll bar and 10 rows, no Next / Prev (the engine pages with Next / Prev - its other lists too; a
      question for Tom below); the item / shop lists' Next likely clamps the same way (coab's shared list
      routine) - not changed, not checked; navcheck's "Save Which Game" N3 (Curse, Secret) fails before and
      after this change - to look at.
      [Closed: Its open points closed 2026-12-05 (v0.264.2): the Dark Queen's scroll-bar question answered by v0.210.9 (Next / Prev in every game); the item and shop lists now stop at the last full page in every game (coab's menu_scroll_page, the list routine the spell lists share); navcheck's Save Which Game N3 was the check's own false alarm, fixed in v0.211.5 (navcheck Curse / Secret / Champions / Queen 0 failures, 2026-12-05).]
- [x] v0.210.7 (Tom, 2026-11-18 13:43: "Fix the special spell slots, and test the other games ... magic items,
      classes, Gods, whatever ... verify ... compared to DOSbox"). Fixed, from each original's code: (1) the
      specials (spells 101-107, "Special") of Champions and Death Knights - a cleric's, god 4 three, god 6 none,
      any other one, less those memorized (Champions GAME.OVR 0x1AD6E, Death Knights 0xEBFC): listed, counted
      on their own "Special" line, memorized (they couldn't be before); (2) Death Knights' moon extras take a
      magic-user spell of any level, counted over levels 1-8 (0xF600 / 0xF180; Champions' stay levels 1-5);
      (3) a load learns the spells the classes give, as the originals' load does (Champions' KAL: Resist Cold
      in the original's list, not in the engine's); (4) the Ring of Wizardry by each game's code - none in
      Death Knights (its slots routine 0x365E8 doubles nothing), the Dark Queen only the first ring (DQK.EXE
      0x624A9); Curse / Champions / Gateway levels 1-3, Secret / Darkness / Treasures / Queen the 5th (as
      before). Checked: DOSBox against the engine on the memorize screens of Death Knights' Celeste and
      Champions' KAL (memorized spells cleared - CLEARSAVE): lists and counts identical; the stored slots of
      every character in every game's saves against the engine's own reckoning (RULECHECK: 0 slot differences,
      nine games); behave levels (slots by class, level, Wisdom / Intelligence, against the programs' tables);
      saveload 0 problems (nine games); host tests. Not checked in DOSBox: the Dark Queen's memorize screen
      (its new Bonus line), Darkness's / Treasures' "spells OK?" list (Death Knights' family). [2026-11-29: a new
      Krynn cleric gets the god's specials in its book at creation - Champions, a human cleric of Mishakal made in
      DOSBox (Memorize: Special Remove Curse, Bless, Charm Person; 1st Bless, Cure Light Wounds, Detect Magic,
      Protection from Evil, Resist Cold) and in the playsim (CREATE=6,0,0,3,0: book 1 3 5 6 8 104 105 106) - the
      same.]
      [Closed: Its DOSBox gaps checked 2026-12-05 (v0.264.2), the original beside the engine on the same saves (memorized spells cleared): Darkness's Dominic and Paine, Treasures' Mellia - grimoire, pages, counts and the "spells OK? Keep Exit" list the same; the Dark Queen's Lenduira / Maigureigne - the Special and Bonus lines right, but its screen lacked the original's two sunk boxes, its spells sat a column too far right and the caster's name was pink in camp (fixed). Found and fixed in all three Krynn games: a god's special is memorized once - the originals' grimoire drops it once picked (Champions' KAL, Death Knights' Neacail, the Queen's Maigureigne: Remove Curse gone, two specials left); the engine let one be picked three times. Every game checked (Champions, Darkness, the Queen): No / Exit on the question shown as Memorize opens drops the waiting spells and opens the grimoire (the engine went back to the magic menu). Death Knights' memorize window has the bar at row 16 (missing).]
- [x] v0.210.4 (Tom, 2026-11-18 11:10: with v0.210.3 the 5.0"'s music is right, but taps "do not
      seem to land at all. Then they land all at once"): v0.210.2's full drive on the I2S pins taken
      out again (GPIO 17 / 18 beside the touch's I2C 19 / 20 - the likely cause); the touch reset stays
      RST only (LovyanGFX's own config for this pin layout, Sunton 8048S050, does the same). Tom: taps on
      the 5.0" - at the title with the music playing and after it (in the 3D view); and the music still
      clean? If taps are still late: only while music plays, or always?
      [Closed: Superseded by v0.210.6 (the item kept for Tom above) - 2026-12-05.]
- [x] v0.210.2 (Tom, 2026-11-18: Death Knights' / the Dark Queen's AdLib intro music "harsh static"
      on the 5.0", fine on the 3.5"): the GT911's reset no longer drives GPIO 18 (the touch's INT is
      the NS4168's LRCLK; the old reset's INT sync likely left the touch chip driving the line against
      the clock - the maker's FNK0115Q sketches never drive it), the I2S pins at full drive. Tom, on
      the 5.0": (a) the intro music of Death Knights / the Dark Queen; (b) taps still land (the chip
      may now answer at 0x14 - the serial line's "[touch] GT911 at 0x.."); (c) did Hit / Miss / the
      step sound right before this build? If the music is still static: does it change while
      touching the screen? (The 4.0" S3 - the same 16-bit music path - plays it perfectly: Tom,
      2026-11-18; so the 5.0"'s static is its own wiring.)
      [Closed: Superseded by v0.210.6 (the item kept for Tom above) - 2026-12-05.]
- [x] For the PortMaster session (v0.209.1): play::Options `coin_exchange`, `oil_burns` (Enhancements now,
      `rules::enh`); kAdndItems is PoolRad's Flame Tongue only; Coin Exchange's old bit 0x20 is free.
      [Closed: The port has both lines (Coin Exchange, Flasks of Oil - PM main.cpp MCoins / MOil), checked 2026-12-05.]
- [x] **PortMaster port, Save Slot Info (v0.207.0)**: the port defines
      `plat::file_time` (stat + localtime: "Nov 17 2026 09:41 PM") so its
      saves show their time; `play::set_side_panel(true)` when the Companion
      stands beside the game (wide panels) - the party then shows in it
      (`play::saves_shown()`: its Party view), else in the game screen's
      right half; the Settings line Save Slot Info (Options::save_info).
      For the port's session when the pin moves.
      [Closed: Done in the port (PM 0.11.0 - plat::file_time, set_side_panel, the Settings line), checked 2026-12-05.]
- [x] Try v0.196.6 (Tom, 2026-11-11: "my characters ... fail to ready
      their missile weapons and charge into melee"): Quick with Missile
      ticked now readies a loaded bow / crossbow / sling whenever no foe
      is next to the character, at every step of its turn. Found: the
      originals (and the engine until now) choose the weapon once, at the
      turn's start, and by a rating that keeps a much better sword over
      the bow - so a fighter who started its turn next to a foe walked on
      to the next one sword in hand. Your save F's fighters (+5 bows,
      arrows readied) shot in every test fight from it; tell me where it
      still happens (thrown things - darts, oil, holy water - stay by the
      games' rating).
      [Closed: Superseded by v0.218.0 (Quick's weapon by its expected damage - the item kept for Tom above) - 2026-12-05.]
- [x] "Game Enhancements" (Tom, 2026-11-01: "We may need to have another
      toggle/list in addition to Game Fixes ... I'll think about that"):
      should additions like Pool's camp Fix get a list of their own
      beside Game Fixes? Meanwhile Camp Fix sits with the comforts
      (Settings key Camp Fix, features.h CYD_CAMP_FIX). Don't ask again -
      Tom's to decide.
      [Closed: Answered by Tom's menu tree (v0.209.0, 2026-11-17): the Enhancements page beside Game Fixes and the AD&D 1E Rules; Camp Fix is an Enhancement - 2026-12-05.]
- [x] Try (2026-11-06, not pushed yet): Cheats - Trainer (the game's
      training hall party menu: Train any class free, Modify on anyone)
      and the Max Hit Points switch (Cheats tab or Settings, off by
      default: training's hit dice at their highest). The Trainer's Modify keeps a trained character's own hit points as
      the highest allowed when the game's bound (made for new characters)
      is lower (Claude's choice, v0.169.0).
      [Closed: Pushed long since and used all through the play-throughs (the Cheats page since v0.209.0) - 2026-12-05.]
- [x] Try (2026-11-06, not pushed yet): fights at game speed 0 - the
      engine waited 0 as 4 everywhere; now 0 waits nothing, as the
      originals (playsim: Curse's test fight 116 s -> 11 s, Pool's 181 ->
      9 s). A new game starts at 4 (Pool 1), a saved game at its own.
      [Closed: Pushed long since; the fight's pace is the Speed option's (Tom, 2026-11-10) - 2026-12-05.]
- [x] Pool's journal references (2026-10-31 fix): tap **Rescan** once
      (JOURNAL.DAT gets the 18 City Hall proclamations), then try the
      City Hall's postings, a tavern tale and the cabinet's "ENTRIES 23
      AND 14" (Back shows the second). If tavern tales still show only
      "Read Tavern Tale N ...": is the card's Pool the GOG or the Steam /
      SNEG release? (SNEG's journal comes from the Gold Box Companion,
      which has no tales or proclamations.)
      Answered (Tom, 2026-10-31: SNEG Pool on the 5.0" S3 - a tale said
      "unknown edition"): the next build reads the SNEG PDF's own text.
      [Closed: Answered (Tom, 2026-10-31) and done: the SNEG journals' text read from their PDFs (2026-10-31 on) - 2026-12-05.]
- [x] SNEG journals from the PDF's text (2026-10-31, not pushed yet): start
      the board once (it shows "Preparing Journals" and reads each SNEG
      journal PDF - a minute or two each; or tap Rescan); then in Pool:
      a tavern tale, the City Hall's proclamations, and the Game menu's
      Journal PDF tab (the book as text, Prev / Next through the pages,
      Zoom = text size). Also Curse SNEG's tavern tales. Send Logs if
      the scan log says the text couldn't be read (memory).
      [Closed: Pushed long since (the Steam journals' text, its fixes v0.221.x) - 2026-12-05.]
- [x] The 5.0" boards (`TTB-CYD-GBGE_5.0in_Capacitive_ESP32-S3`, the
      FNK0115Q first; then the Hosyond - its back / box against the
      Freenove's): (1) the picture: 640x480 in the middle, black bars at
      the sides, colours right (red / green / blue blocks in Settings -
      if red and blue are swapped, Swap Red/Blue fixes it; say so and
      the board's default changes), no flicker or shifting (also while
      saving and in a fight); (2) touch: taps land where the stylus is,
      in both Rotate 180 settings, light taps seen, nothing from the
      bars; (3) the brightness slider dims the backlight (or only on /
      off?); (4) sound: Hit / Miss and the step sound, whole, and touch
      still fine while sounds play (the touch's INT pin is also the
      amplifier's LRCLK); (5) the serial line (115200, the CH340's port)
      shows "[lcd] whole screen doubled ... us" and "[touch] GT911 at
      0x.., 800 x 480" - send those two lines; (6) Send Logs after a
      fight.
      [Closed: Superseded: the 5.0" was tested by Tom (2026-10-31, marked tested) and its later questions have items of their own - 2026-12-05.]
- [x] Flash the latest build and play a fight-heavy session on the 4.0"
      and the 3.2"; then Send Logs. What to look for: room left in fights
      (MEMORY.TXT), Hit / Miss sounds all through a fight, whether drawing
      feels slower with the 4-bit screen (v0.87.0).
      [Closed: Superseded (v0.87.0's check; the boards have been played on through every game since) - 2026-12-05.]
- [x] The 4.0" S3: does sound play (the codec, v0.103.1)? (Send Logs
      after a fight.)
      [Closed: Answered: Tom, 2026-10-16 (Step and the other sounds work) and 2026-11-18 (the 4.0" S3 plays the music perfectly) - 2026-12-05.]
- [x] Try the items with the ITEMTEST characters (sent 2026-10-12 as
      ITEMTEST_characters.zip: Curse's six in its SAVE folder, Pool's five
      beside its SAVGAMA.DAT; what each carries in ITEMTEST.txt) and
      report what doesn't work as in the originals.
      [Closed: Dropped - as Tom did Gateway's (2026-11-29: "I'm not doing that"); Claude's item checks stand (behave items, every item of every game, 0 failures) - 2026-12-05.]
- [x] Try Quick Actions (2026-11-09, not pushed yet; SPEC 11): the Game
      menu's Quick tab (Exit Game is a narrow two-line key now) - since
      Tom's note the same day an engine page on the whole screen (names
      down the left, NPCs marked; the chosen one's switches as keys with
      boxes and full words; what the last tapped does under them; "?").
      Check it reads well on both sizes and the 5.0"; tap a name, flip
      switches with the stylus (each lights as it touches); the "?"; a
      fight: set a fighter to Melee off (it guards beside a foe), Move off
      (it holds its square), Guard off (its turn just ends), a cleric to
      Turn Undead off, someone to Bandage First (a dying friend bandaged
      first thing in its turn), then Quick; the switches follow a
      character into another save / the next game (QUICK.TXT on the card,
      readable). Settings - Quick Actions off hides the tab and plays
      Quick as the originals. Also new (a fix, round 12): the computer
      (Quick members, NPCs) bandages in its move step as the originals,
      not first thing; PoolRad's never bandages.
      [Closed: Pushed long since and used through the play-throughs; Tom's later Quick notes (v0.196.x, v0.218.0) have their own items - 2026-12-05.]
- [x] **PortMaster port, Character Info (v0.211.0)**: `play::Options::add_info`
      (on by default) wants a Settings line under Enhancements there.
      [Closed: The port has the line (MAddInfo), checked 2026-12-05.]
- [x] Curse play-through (Tom, 2026-11-16; the Project's claude/playthrough_curse.md; Tom's
      tactics: a line, the best-armoured on the corners, casters behind, missiles for all,
      Sleep / Hold Person / Stinking Cloud, focus fire). 2026-11-17: Tilverton, sewers,
      hideout, wilderness, Hap (patrols / barn counts checked), the Dracolich Cave (Silk's mark,
      Crimdrac) and the Wizard's Tower's roof done; next: the tower's floors, Yulash.
      2026-11-19: through Yulash, the Pit, Zhentil Keep, the Burial Glen and the Myth Drannor
      ruins to Tyranthraxus's door in the Grand Ruined Temple.
      Open questions found on the way:
  - [x] The final battle - WON 2026-11-19 (Tom: cheat - the save given the walkthrough's items,
        stats and spells; then "Kill the priests first": both casters' wands at the high
        priests). The ending (PROGRAM 8) played through to "You have won!" and the party menu.
        Curse's play-through is complete.
  - [x] The Scroll of Prot. Paralyzation (the PortMaster session, 2026-11-27): it DOES give an effect -
        0x6D - in the engine as in the original (DOSBox: readied, Used in camp, saved - the character's
        .FX file has the same new entry, 6D 00 00 06, in both; Used unreadied: nothing, in both).
        What 0x6D does (Curse GAME.OVR: handler table DS 0x6FC0 + 4 x effect, 0x6D -> 0x1208B ->
        0xFF00): it cancels an effect 0x34 (paralysed) being given through the add-with-event routine
        (0x37302, event 9) - the spells' path; a monster's paralysing touch (effect 0x43's handler
        0x11395: a save, then the plain add 0x36412) is not stopped. The engine: Curse's
        mon.no_paralyze = 0x6D, checked in `resisted` (spells) only - the same.
  - [x] (2026-11-27) The drow gear vanishing on the way to the overland (the play-through's open question): the
        original's own - Curse's scripts DESTROY ITEMS the drow mace / chain mail / long sword (types 0x5E / 0x60 /
        0x61) at the way out, "YOUR DARK ELF ITEMS FADE AWAY IN THE SUNLIGHT." (ECL5 blocks 48 / 53; ECL4 34 / 37 the
        chain and sword). The engine runs them.
  - [x] The Cheats tab at Curse's travel menu and menu-only towns too (Tom, 2026-11-16) -
        v0.204.0
  - [x] (2026-11-27: the script's own - ECL5 block 51 0x9387-0x940C reads the challenger's figures (op 0x2A) and
        rolls d100 against them, a non-caster at a 5-point handicap: a fighter can win by the dice, in the original
        too; the engine runs the same script) Curse's sphere duel in the Wizard's Tower: a fighter (Aldric) won it though its text
        says only a mage controls the sphere - what decides the outcome in the original?
  - [x] Tom: the big Curse fights - answered (2026-11-16): take every item, sell plain ones and
        identify the high-priced (the Merchant cheat), give magic items to who uses them best,
        Modify the party (the Trainer cheat), go in at full strength; a smarter driver (drv3.py).
        Dracandros's courtyard won so. Auto Join on take - v0.205.0.
  - [x] (2026-11-27: byte_1D8AA is coab's can_draw_bigpic - a drawing flag; PROGRAM 9 camps, then EXIT (coab
        CMD_Program): the square's script runs again at the next step, as the engine) DOSBox: after the Thieves' Guild master's PROGRAM 9 camp the engine runs his speech
        and the fight at the party's next step (4C17 = 1); the original sets byte_1D8AA = 1
        there - does it run the square's script at once after the camp?
  - [x] v0.220.0 (the PortMaster session, 2026-11-26): the Girdle of the Dwarves cutting Thorin's
        hit points 56 -> 40 is the ORIGINAL's - seen in DOSBox with a PoolRad dwarf fighter 8
        (Constitution 16, 56 hit points; THORIN.CHA made from a PoolRad .CHA) added by Add
        Character - Pool, the Girdle traded from Travis and readied: Constitution 17, 40 hit points;
        the engine the same from the same file. A character CREATED in Curse gains as it should
        in both (a new dwarf fighter +5; stock Travis 34 -> 36). So: Game Fixes' Imported Hit
        Points (`kFixImportHp`, Curse, on by default) - no former class: every level counted
        (the same test 64; NOFIXES=1 40). Host test in test_dax (fix off / on). Not checked: the
        ioun stone (same routine), an imported character taken on to Secret.
  - [x] v0.221.0 (the PortMaster session, 2026-11-26): Curse's dwarf poison save 14 vs PoolRad's 10 -
        the ORIGINAL's sum (Curse GAME.OVR 0x3B654: the bonus ADDED to the number; 0x36382: the save made
        when roll + changes >= the number), a bonus that hurts. Game Fixes' Poison Save Bonus
        (`kFixPoisonSave`, all but PoolRad, on by default) takes it off the number instead (PHB pp. 15,
        17). behave classes checks both ways. Read in Curse's code only - the other games' sums are
        the engine's earlier readings ("as the games do"); the fix turns whatever the engine added.
  - [x] v0.221.11: Curse's camp on the travel map (seen 2026-11-19, outside Zhentil Keep): the camp is drawn over the
        map with no party list, so View / Drop act on the first member only - the player can't pick anyone
        else there. DOSBox: does the original's travel camp show the party list (as Death Knights' PROGRAM 9
        camp does, v0.210.1)? Then the same for Curse.
  - [x] (not reproduced here, 2026-11-27: seed 11 fight 0 ends cleanly with this repo's save A - no LEDERA in it - and
        150 more Curse fuzz fights, seeds 11-16 x 25, 0 rule breaks; the port's games folder had another save) (2026-11-27, the PortMaster session) fightfuzz Curse seed 11, fight 0 (FUZZONE=0; two salamanders): "!! RULE R10"
        - past round 120, no attack since 65, LEDERA and a fleeing SALAMANDER left; the same before v0.221.12 (not the
        aim change). Why no 15 rounds' end there?
  - [x] v0.222.2: Add Character lists 48 entries at most (a save folder with many slots hides some) - now 128, the
        list's block on the heap only while the party menu needs it (gone at Begin / make_room; Data 1.5 KB smaller).
        Checked: playsim, Curse's save folder with 76 .GUY files: 81 entries listed (was 48); behave toggles E3.
  - [x] v0.221.12 (the fight's aim below). (2026-11-26, the PortMaster session, the original in DOSBox with the engine's save - the playsim's GIVE: in camp,
        Use on a Dust NOT readied does nothing one can see, the list stays; readied, Use takes it - gone from the
        list, nothing said. So "nothing happened" is the original's own for an item not readied. Not tried: in a
        fight; whether Mira's was readied.) Curse's hideout leader fight: Mira's unidentified Dust (Dust of Disappearance) - Use in the
        fight left the items list up and nothing happened; what does the original do?
        2026-11-27, the engine in a fight (playsim, save A's tavern fight, FIGHTOPS View Items Ready Use): readied, Use
        takes the turn - "MATHEW uses an item", then each member "is invisible" - the dust works there. So Mira's
        "nothing happened" fits a Dust not readied (as in camp, the original's own). Still not seen: the original's
        fight (no fight save for DOSBox here). The playsim's fight loop now goes on while a fighter's View is open
        (it ended there and read the parked 3D view - a crash of the harness only).
      [Closed: COMPLETE 2026-11-19 (the final battle won, the ending to "You have won!"); its two open questions moved to Claude's list - 2026-12-05.]
- [x] Game speed (2026-11-06): the rest messages' pause - DONE v0.196.2:
      the game delay, read in PoolRad's and Curse's rest routines (SPEC
      12 "Game speed"; the later games taken as the same); Gateway's / Treasures' /
      Dark Queen's letter wait and game delay - READ 2026-11-29 (DQK.EXE):
      its Delay(ms) (0x108BA) counts its own 72.8 Hz ticks (the timer chip
      set to 0x4000 at 0x1762D, counter DS 0xCDA6; ms x 72 / 1000 ticks,
      the remainder a random round-up) - the letter printer waits
      Delay(speed x 3) after each letter while DS 0xAE65 is set (0xCE96 /
      0xCF4E / 0xCF98), the game delay is Delay(speed x 100) (0xD369;
      speed = the game block's byte 0x12): both as the engine has them.
      [Closed: Both parts done: the rest pause (v0.196.2) and the Dark Queen's letter / game delays read 2026-11-29, as the engine has them - 2026-12-05.]
- [x] Cheats' Trainer / Max Hit Points (2026-11-06): playsim-checked in
      all nine games (TRAINTEST / MODTEST / MAXHP); the Cheats tab's two
      columns of keys (5 keys) only built, not seen on a board.
      [Closed: Superseded: the Cheats tab became the Cheats page (v0.209.0, v0.256.0); seeing it on a board is part of the Character Editor's item - 2026-12-05.]
- [x] Cheats tab (2026-11-01): checked in the playsim for Pool, Curse,
      Secret, Darkness, Treasures, Gateway, Death Knights (Healer /
      Merchant / Sanctuary) - Champions since v0.212.1 (its outposts' menus; used all through its
      play-through) - the Dark Queen's too (2026-11-29 review: the Healer / Merchant / Trainer / Sanctuary used all
      through its play-through, 2026-11-25..27; the Merchant's factor 16 is every game's by Tom's choice -
      2026-11-01, the goods' own prices). The 320x240 / 480x320 tab
      and keys only built, not seen on a board (QEMU has no screen).
      [Closed: Superseded: the tab is gone (the Cheats page, v0.209.0); every game's cheats used through its play-through - 2026-12-05.]
- [x] Rule tests (2026-11-01; CLAUDE.md "Rule tests"): the fight checker
      (R1-R12), `fightfuzz` and `behave matrix` run clean on all nine
      games. Fixed from them: cornered fleeing fights where it stands
      (Pool part 16's open (c), the endless mummies), the to-and-fro
      flight, no morale test while fleeing, items / spells / Turn Undead
      before a flight, the free attack's hold, moves below 0, Champions'
      Fire Shield question, casts not putting off the no-attack end,
      Quick under fear + berserk; Game Fixes: saves below 0, a step
      taken held. Round 2 (2026-11-01): confirmed in every game's program
      (Secret, Darkness, Champions, Gateway, Treasures, Death Knights,
      Dark Queen): only an attack resets the 15 rounds (the one writer
      of the limit past the fight's start), the fleeing turn's shape
      (moralFailureEscape's third back-step). Fixed: panic for a turn
      only (each game's FleeCheck clears it first) and "is forced to
      flee" in every game; the morale test's moves with haste / slow and
      Curse never below 0; a lightning bolt bouncing between two walls
      for ever (the fight hung - Darkness, all games); Dark Queen's
      Entangle 0x1B / Power Word Stun
      0x6A (Death Knights' 0x06 for both is its program's - effect 6 is
      held there); Game Fixes: Protection from Evil's -2 to hit, a save
      never worse a level up (paladin 8th, Darkness's / Treasures' thief
      19th). The lich's 104 / 81: its MONCHA record as stored, DQK's
      LOAD MONSTER copies it (R6 lets it stay). Added: the matrix's
      weapon immunities, images / displacement, morale, spells on every
      status; `behave levels` (classes to their last level, Wisdom
      bonus, money sums, camp cures) and the monkey's party checker - all
      clean on the nine games. Open: (1) R10 still flags all-Quick
      stalemates the rules allow (Queen's chromatic dragons nothing in
      the party can hurt) - not bugs, the player would act; (2) not done
      yet: shops' buy / sell / Id prices against the originals, treasure
      sharing by the rules, encumbrance and movement, wands / scrolls /
      potions' use outside fights, poison / disease clocks over a rest,
      level drain and Restoration in the later games.
      Round 3 (Tom, 2026-11-01: "did you check if they were correct?"):
      `behave levels` parts values / multi check every value at every
      level against each game's own program tables (scratch oracles
      oracle_lv_<game>.txt from lv_oracle.py) - single classes (Krynn
      gods / robes / orders too) to their last level: THAC0, saves,
      attacks, hit points (dice, Constitution 18 / 16 / 12 / 5, past the
      hit dice), slots by Wisdom / Intelligence, thief skills by
      Dexterity, experience, last level; multi-classes a class at a time.
      Clean on the nine games. Fixed (Game Fixes): thief skills below 0
      (wrapped to 251%), the Dark Queen's empty save rows past 18th, its
      hit points (signed, at least 1), the Krynn paladins' hit points.
      [x] Curse's / Gateway's / Pool's multi-class hit points (the
      Constitution for every class held, never the fighter's 17+ bonus) -
      decided by Tom 2026-11-06: each class's hit points as a single
      class's, summed, divided by the classes - Game Fixes, every game
      (`create::multi_hp`, SPEC 12; after v0.170.1). Max Hit Points at
      creation too (Tom, 2026-11-06). Not in round 3: turn undead, spells learned
      at training, Krynn moons, demihuman race limits past Curse /
      Gateway.
      the party can hurt) - not bugs, the player would act. Round 3
      (2026-11-06): `behave economy` (weight, armour / load movement,
      Sell, Id, Buy, Share, Take, Appraise, Cheats, wear / unwear, rest
      healing and effect clocks) and `sweep campfuzz` (random camp
      actions, CF1-CF3 + the party checker) - clean on all nine. Fixed
      from each program: Curse's family sells every pile count / 20,
      Secret's type 0x49 one's price; Sell's coins as each pays them
      (Champions steel); Id 100 in Secret / Champions; Curse / Gateway
      pay rounded as Pool; Champions' coin worths (DS 0x0F46); plain
      armour gets no +3 movement in any game (Curse did; coab's facts
      leave the test out); Gateway's item facts had slid (types read 16
      a row, effect 0x18 doubling movement); Champions' arrows are 30 /
      12; elves' / kender's weapon bonus in Champions, Death Knights,
      Darkness, Treasures; the Dark Queen's Sell / Id; View's coin
      Trade / Drop Esc and a late coin number opened the last shop's
      counter in camp. Open: (2) wands / scrolls / potions' use outside
      fights, poison / disease over a rest, level drain / Restoration,
      ageing - not checked by rule yet. Done 2026-11-09 (round 9): (3)
      Darkness's save A camps in a town, where its Rest is off the menus
      (correct); with CFSANCT=1 the camp fuzzer rests (38 rests, clean),
      and it now leaves the icon editor / Alter soon; (4) Champions'
      Appraise paid value / 5 platinum and Curse's gem values - its own
      (GAME.OVR 0x2D21B) are halved (appraise_div 2) and paid in steel
      (0x2BAE4: room, the rest to the pool) - fixed; economy's Id now
      puts all its coins in the purse (0x2A18F's worth, 0x2BA47's
      payment) and G1 checks the steel; (5) Curse's armour movement read
      in its code (GAME.OVR 0x378C3: plain chain mail 9, +3 only with a
      plus) - as here, no DOSBox run needed.
      [Closed: Its open points were taken by rounds 4 - 24 (rest / poison / disease clocks, level drain and Restoration, Haste's ageing, item uses - the Project's rules_round*_facts.md); R10's all-Quick stalemates are the rules' own - 2026-12-05.]
- [x] Money with Game Fixes (Tom, 2026-10-31; SPEC 12 "Money"): done for
      Pool, Curse, Secret, Gateway. (1) [done v0.236.0] Champions joins, by its own worths (DS 0x0F46: silver 1 -
      weighs nothing, kept as it is - copper 5, bronze 10, platinum 25, steel 50; `rules::set_coin_worths`);
      checked: host test, behave economy (I1 / T3 / K2 against the program's worths, Champions 15 / 0; PoolRad,
      Secret, Gateway, Darkness, Knights 0 failures); (2) Tom's rates were 2e's (1 pp = 50 sp); the engine
      keeps the games' own (1e: 1 gp = 20 sp) - told Tom 2026-11-27; (3) [done 2026-11-27] the wagon
      driver (Pool 2:9 0x94D9, its payer 0x8056) run in the playsim: 50 gold each paid the 250 from the first
      five (the NPC's untouched), 30 each refused ("YOU DON'T GOT THE MONEY"), 20 platinum each paid; the same
      with NOFIXES=1 (sim SETMONEY takes a list now).
      [Closed: All three parts done (v0.236.0, 2026-11-27) - 2026-12-05.]
- [x] **Engine screens for ports**: the platform layer is done
      (v0.91.1: src/game + src/engine use only src/platform/*.h); still
      CYD-only are the engine's own screens (Settings, journal viewer,
      library, logs - `ui/viewer.cpp` etc. draw with LovyanGFX). For a
      PortMaster port: draw them through ui:: primitives a port supplies.
      [Closed: Superseded: the PortMaster port and the Android app draw their own screens - 2026-12-05.]
- [x] S3 / C5 follow-ups once Tom has run them: fix what his reports show
      (colours, touch direction, sound level - the codec's volume is
      0 dB); then the 8-bit canvas for the VGA games there.
      [Closed: Done: both tested by Tom; the VGA games run in 256 colours there - 2026-12-05.]
- [x] **Secret of the Silver Blades** (started 2026-10-12; facts and the
      work plan in the Project's claude/secret_facts.md; SPEC 6c). Done:
      program layout, words, scripts, frame, font, title, Screen / Walk
      Test (v0.92.0); the 439-byte record and the saves (v0.93.0); party
      menu, Load, Begin into Priam's house (v0.94.0); the rule tables,
      areas (v0.95.0); the scripts' view of a character (v0.96.0); View
      Character (v0.97.0); item names (v0.98.0); fights (v0.99.0: tables,
      monsters, effects, most words). v0.108.0: its temple (free, its
      own words), the shops' Take / Appraise / coins words, Appraise's
      halved values. v0.107.0: View's menu (all games) and
      Secret's View panel. v0.106.0: its monsters' abilities
      (no Turn in the original). v0.105.0: the spells' words (fight
      and camp), Heal / Harm / the Elixir of Youth / the druids' spells,
      item words. v0.113.0: the exploring menu's Move. v0.114.0: Alter and its Level. v0.115.0: the vault. v0.115.1: item names from their words. v0.115.2: View's coin choice on its panel. v0.116.0: Delayed Blast Fireball's delay. v0.116.1: the version screen. v0.116.2: the fight's colours (compared with DOSBox). v0.116.3: the remorhaz's swallow. Next, a chunk a commit:
      a dwarf's saves: the original's training recomputes the saves from
      the tables (Epona, DOSBox) and effect 0x61 adds the Constitution
      bonus at the roll (as the engine), yet the GOG save's Malachite (a
      dwarf F/T) kept his lower saves through a training in DOSBox -
      unexplained (secret_facts_2.md 28); approaching monsters (SPRIT1:
      sprites drawn as Curse's, not compared with DOSBox; the sky checked
      at the vault's door, v0.116.1); more behaviour tests (sweep's
      `behave secret` has THAC0, saves, training's hit points, the Level,
      the vault, the spells past 100, the cockatrice / remorhaz / iron
      golem - 239 checks, 0 failed, 2026-10-17; more of its monsters'
      abilities to add). v0.117.0: playable (Tom, 2026-10-18: Play on
      its game page). Done: the full checks - monsters (v0.120.1),
      spells (v0.121.1), items and situations (v0.124.0): 5,412 checks,
      0 failed; the ITEMTEST characters sent to Tom (2026-10-18).
      Still open: scroll bundles (Join on scrolls - not in the engine);
      Buy / Id prices, Share / Take / Pool, Look, the training hall's
      screens, the whole party dying, importing Pool (.WHO) characters -
      not checked yet; the unsure points in secret_facts_2.md 29.items.3
      / 29.situations.0b.
      Reviewed 2026-11-27: Buy / Id / Share / Take / Pool / Appraise - behave economy (round 3, all nine games);
      training - the play-through and v0.211.10; the whole party dying - playsim (save A against 20 of monster
      69, HP 1: the rejoicing page, then the party menu); characters from Curse (PoolRad's among them) - the
      play-through's party came that way; the effects lost at the roll (invisibility, blink, displacement, Dispel
      Evil) - behind Game Fixes (kFixSOwn). LEFT: scroll bundles; the 29.items.3 unsure points (Boots of Speed's
      AC growing, the fire ring twice / its byte wrap, giant slaying's natural 1, the Ring of Wizardry put away,
      potions of speed / invisibility lasting, a cleric's 6th-level slots); Malachite's saves; approaching
      monsters against DOSBox; the outdoor field's flags (below); old-age death (not in the engine);
      New Verdigris's shops after the end; rest's "Whole Party Is Healed" wording.
      v0.224.0 (Tom, 2026-11-28): scroll bundles done (SPEC 12; Bundle Weight / Bundle Scribe Warning Game
      Fixes; the Scroll Bundles Enhancement for the other games); a scroll being scribed now asks before it's
      parted with; old age after a fight (GAME.OVR 0xB772); rest's "The Whole Party Is Healed" checked (every
      288 steps, whether hurt or not, row 19 colour 10 - GAME.OVR 0x2BEB3: as the engine). New Verdigris after
      the end: its scripts test 4CD9 ("RATHER BARREN SHOP") - the engine runs them; not walked.
      Giant slaying's natural 1 (29.items.3): the attack roll (GAME.OVR 0x36E22) misses a natural 1 before
      phase 0xA's +1 - a miss, as the engine; 20 counts as 100. LEFT: Boots of Speed's AC, the fire ring,
      the Ring of Wizardry put away (the original counts with an uninitialised local - not reproducible; the
      engine forgets those past the count), potions of speed / invisibility lasting, a cleric's 6th-level
      slots; Malachite's saves; approaching monsters against DOSBox.
      v0.224.2: the rest of 29.items.3 read in GAME.OVR - Boots of Speed (the target's AC recalculated before
      each attack: +2, not growing), potions of speed (5d4, 0x2D5E2) / invisibility (no limit) and a cleric's
      6th-level slots (Wisdom 17) as the engine; the fire ring is applied once (spells never read [0x87D4])
      but a die at a time in a byte, 1 - 2 = 255 - kept, **Fire Ring Damage** (Game Fix) the AD&D way.
      Malachite (DOSBox: fighter 8 / thief 9, exp 300000 -> 250000, saves unchanged after training; Unicorn
      run of 0x3C644): the saves routine reads a thief's former-class row 0 (10 7 5 9 6) - kept, **Thieves'
      Saves** (Game Fix): no row 0, a human's former classes count. Train asks Pick Character first (DOSBox:
      Drop / Modify / Train / Human / View / Remove; the engine's party.pick since 2026-11-14).
      Approaching monsters (2026-11-28, DOSBox): New Verdigris's Black Circle attack (ECL1 block 16 0x8638:
      SETUP MONSTER sprite 0x42 / 0x45, max 2, two APPROACHes; a save with 0x4C2D = 1, 15% a street step) -
      the original shows the far frame, the near frame, the view redrawn, then the picture; the engine's
      SPRITESHOT frames 2 / 1 at the same view: same pixels, same places, same colours. DELAY (op 0x3A) is
      the speed x 100 ms (GAME.OVR 0x3961 -> START 0x540:0xBF7, DS 0x67D6 = the speed) as the engine;
      DOSBox showed ~0.08 s a frame - Turbo Pascal's Delay runs short there, not the game's rule. Secret's
      29 list: done.
      [Closed: Everything on it done (its 29 list: 2026-11-28) and its play-through complete (2026-11-22) - 2026-12-05.]
- [x] PortMaster / Android chats: Gateway now runs in VGA there when they move the pin (nothing to change; the
      underwater fight's colour 8 is in the engine's palette - fight_colours() stays 0).
      [Closed: Done (PM 0.42.0, app 0.32.0) - 2026-12-05.]
- [x] Champions of Krynn (v0.147.0, SPEC 6g): Play on, in testing - plays
      end to end in the playsim; moons, gods, knights (petitions, Change
      Classes), kender Yell, draconian deaths (bozak, baaz), creation,
      Modify, the overland; matches DOSBox (title, party menu, View, the
      start); behave champions; budget fight 129.8 KB. Game Fixes: thief
      skills by race (the original reads Curse's race rows), a knight's
      saves (the original gives every knight row 7's level-0 saves).
      v0.149.0: its GOG journal table (88 entries, 57 tavern tales - the
      PDF reader now takes cross-reference / object streams; Rescan
      needed), the kapak's acid pool, "WHERE DO YOU WISH TO GO?" kept in
      shops / temple, its sound effects (the SSI driver in START.EXE, as
      Secret's). The title music since v0.199.0. In-game effects against DOSBox (2026-11-29, PC speaker): a fight on
      Auto recorded (Ctrl+F6 capture) and each of its 35 sounds matched by its pitch track to the engine's
      renders (SOUNDMODE=2 SOUNDTEST): hits (e7), the missiles' (e12), e6, deaths (e5), e8 - matches under 0.25
      (tools/devkit/sound). Tandy not needed (Tom, 2026-11-29: it works in every other game). Not compared: which game event plays which effect (only the set).
      [Closed: Its play-through COMPLETE 2026-11-23; the one point left (which game event plays which sound) is on Claude's list - 2026-12-05.]
- [x] Death Knights (Play on, v0.153.0): the GOG journal table (v0.154.1:
      65 entries, 13 not in the book, maps 37 / 44); the playsim crashed
      started at JOURNAL instructions in areas 3 / 5 (RUNAT into blocks
      67 / 82 / 96 / 97) - check it isn't the engine; events block 16 (the intro) - a longer run or the sweep not
      replaying its fight per square; open: DK temple healing assumed free,
      effect 0x44 (feeblemind and drain?), Sivak morale / fleeing. Game
      Fixes: DK thief skills by race (each race its own row).
      [2026-11-29 review] Done: the JOURNAL blocks (Turef 67, Voice Wood 82, Dargaard Keep 96 / 97) and the intro
      (16) played through without a fault in the play-through (2026-11-23); effect 0x44 is Feeblemind by its own
      handler (round 15, rules4 feeble; the drain-2 behind Game Fixes). [2026-11-29, closed] The temple: free, as
      the engine has it - "pay for cure? " (START.EXE DS 0x19DE) is referenced by no code in GAME.OVR or START
      (its neighbour "cast cure anyway? " DS 0x19C9 is, mov di at GAME.OVR 0x41F4) - Darkness's family, whose
      temple never asks a price. Sivaks: no special of their own (MON1SPC has no block 33; the record's plain),
      their morale and fleeing are the game's general routines, checked from its code in rounds 15-19; a fight of
      six (MONSWAP=1:33:6, FIGHTCHECK) won, 0 rule breaks.
      [Closed: Everything on it closed (the 2026-11-29 review) - 2026-12-05.]
- [x] Dark Queen (Play still off - Dev Tools; branch darkqueen4,
      queen_facts_4.md 9-12): in since v0.157.0 - the fights' two rows of
      buttons / status / Aim / Move's Undo Done, names' colours, flags /
      flags 2, monster xp (record 0x54 - checked), sound (SOUNDS.GLB), 256
      colours on S3 / C5, animation (0.5 s), Inv, Modify, `behave queen`
      (creation, train, knights, spells, monsters). Str00 test 50 confirmed.
      Plays from the start through Caergoth, the dragons, the Silver Shark
      and the cave's draconians. Branch darkqueen5 (queen_facts_5.md
      13-18): the Taladas overland (its script's 38 x 30 map, the marker,
      the strait crossings, cities, places, wandering encounters - checked
      in DOSBox), PROGRAM 9 back to the script (its inns), the icon picker
      (Alter, creation), Modify without the items, unarmed THAC0 without
      Strength, Knight New Order's refusals straight back, the camp's cast
      screens, the Sivaks' black row. The overland map's colour cycling
      (the water) - v0.238.0, every picture's records (SPEC); a city's place box shows "x,y" (the original:
      the time only - kept, Tom 2026-11-29: as every other game; SPEC 12); PROGRAM 1 (blocks 58 / 60) is the FINAL picture
      show (v0.200.0); the events sweep's fights in blocks
      36 and 63 (a few of the party against dragons / 17 monsters) ran
      600+ rounds without an end (god mode) - checked in real play
      (2026-11-29, v0.237.1): block 63's eight fights all end (2-13
      rounds, 0 rule breaks); the ceremony walked into from the crypt
      save (3,20 -> 7,21, Attack): both fights end - the first won, the
      second lost on Quick with five left (three seeds), both won with
      the party healed between (two seeds), the script carries on; 0
      rule breaks. (RUNAT into its middle stalled: the playsim's jump,
      not the game - sim.cpp now names a fight left open.)
      Play is on (darkqueen5); the flasher's list says "in testing".
      [Closed: Play on; its play-through reached the end (the windship, Aldinanachru's celebration, Tremor) - 2026-12-05.]
- [x] Tom (2026-10-24 12:57): review in testing - the exploring / camp
      panels keep the originals' white name for the selected member (the
      party menu has the white box since v0.150.0); box them too?
      [Closed: Answered (Tom, 2026-11-06): the party list beside a menu line keeps its chosen member in white letters as the originals do, no box (CLAUDE.md) - 2026-12-05.]
- [x] Treasures of the Savage Frontier: PLAYABLE since v0.145.0 (Play
      on) - the 256-colour parchment, the clock's years and old age, the
      journal (83 entries; the PDF reader takes several pictures a page),
      the camp picture, LUCK texts as DOSBox; late-game screens checked
      in DOSBox from edited saves. Game Fixes: everyone ages a year each
      game year (the originals - Darkness too - age no one until year 100).
      Open: the VGA colour cycling of PIC 130's crown sparkles (no cycle
      facts yet - goes with the VGA work, on hold). (The post-fight old-age
      texts: seen in DOSBox, v0.234.1.)
      [Closed: Its play-through COMPLETE 2026-11-26 (the PortMaster session); its one open point (PIC 130's colour cycling) is on Claude's list - 2026-12-05.]
- [x] Tom: flash v0.104.0 on the 4.0" S3: the touch (keys now light as
      the stylus touches; light taps after a pause, finger and stylus;
      small keys) and the sounds (Settings' sound test - Step, Hit; Pool's
      steps and fights). Also on a resistive board: keys light on touch
      there too. Sounds: Step and the others work now (Tom, 2026-10-16) -
      still to say: any hum or hiss between sounds on the 3.5" now that
      its amplifier stays on? If taps still land off
      the mark, Settings - Recalibrate Touch (new on this board: tap
      each arrow tip) and say whether it helped. Then the yellow tint:
      the display's set-up is the same as the maker's (same gamma and
      voltages), so please try Settings - Brightness all the way up, and
      say which firmware looked right (Freenove's demos?) - the tint may
      be the backlight at 78% (our default) or the engine's own colours.
      [Closed: Superseded: the 4.0" S3 has been played on since (Tom, 2026-10-16 on) - 2026-12-05.]
- [x] Claude: decode any crash line in Tom's S3 logs (CI's
      elf-cyd40s3_st7796_cap for that build, xtensa-esp32s3-elf-addr2line).
      [Closed: A standing rule, not a task: CLAUDE.md "Crash lines" - 2026-12-05.]
- [x] Claude: watch "stack left" in Tom's classic-board memory logs (QEMU:
      1.5 KB at a fight's start); slim the deepest frames if it drops
      under ~1 KB (fight_load_monster 1.2 KB, draw_overland 1.4 KB,
      load_party_text 1.3 KB, save_game 1.1 KB).
      [Closed: A standing rule, not a task: CLAUDE.md ("Stack is watched like the heap") - 2026-12-05.]
- [x] Tom: Secret test characters (2026-10-18, secret_itemtest.zip):
      its files into Secret's folder on the card beside SAVGAMA.DAT
      (README inside), then Add Character -> Secret -> ITEMTEST1 ... 6
      (every magic item of the game between them); say what looks wrong.
      [Closed: Dropped - as Tom did Gateway's (2026-11-29); Claude's checks stand (behave items / itemtest, Secret's 5,412 checks, 0 failed) - 2026-12-05.]
- [x] Tom: try the new library page (v0.103.0) on a board - the art,
      the header keys, the thirds and the triangles.
      [Closed: Superseded: the library page has been in use since v0.103.0 - 2026-12-05.]
- [x] (PortMaster: started 2026-11-14 in its own repo,
      tomtombombadil/PM-GoldBoxGameEngine - its TODO is there. v0.196.52
      added `play::exit_point` for its Back button.)
      [Closed: Done: tomtombombadil/PM-GoldBoxGameEngine - 2026-12-05.]
- [x] A PortMaster version and an Android version of the engine. Route: an
      SDL2 front end (desktop first - Linux / Windows / PortMaster - then
      Android via SDL's Android project: storage access, touch layout,
      lifecycle, packaging). The engine / game code is already portable;
      src/ui (~8.6K lines, LovyanGFX + Arduino SD) and src/hal are the
      board-bound parts. Keep new code portable meanwhile.
      [Closed: Done: the PortMaster port (PM-GoldBoxGameEngine) and the Android app (APK-GoldBoxGameEngine) - 2026-12-05.]
- [x] Blind-spot checks: the cursor-key / tap layer on every list and menu
      of every game; waits against the originals' delay rules; the frames
      within an attack; the cheats and comforts against Tom's specs.
      [Closed: Done 2026-11-06 (navcheck, fx_check, behave features - CLAUDE.md) - 2026-12-05.]
- [x] "Not in the engine yet." left (2026-11-07 gaps sweep, every game):
      spells with no handler only where no player can cast them - Secret's
      row 0x6C (no name, MU 9th), Curse's / Champions' / Gateway's Animate
      Dead rows (monster class) - an item carrying one would still say it.
      PoolRad's Animate Dead in camp skips the original's sight check
      (ovr23 +0x20E9 call) and its effect-allowed check (+0x21B6) as the
      fights' version does. [Read 2026-11-27, GAME.OVR 0x29087 (ovr23 base 0x27018): +0x20E9 is 0x3E0:0x7A(member,
      its field x, y, 1) - the corpse's square on the battlefield, which the engine's fight tests too (stand_up); in
      camp the original reads the last fight's squares (left-over memory) - not followed. +0x21B6 is 0xB0:0x8E(member,
      its max hit points) - the stand-up itself, which the engine does; the power is spent before it as the
      engine's camp does. Nothing to change.] Death Knights' camp Blink taken as Gateway's
      (its camp code not read). [v0.236.1: Knights' camp Blink as the original - DOSBox: the effect, no words.] 2026-11-15 (gaps): no item of any game
      carries one of those spells (testchars' item lists); PoolRad's camp
      Animate Dead stands the dead up as its own stand-up routine (ovr23
      0xb0:0x8e - full hit points, "gets back up"); the Dark Queen's party
      menu Exit asks "Exit to DOS? " (Darkness's asks "Quit to DOS" too since
      v0.226.7 - its own; the others' "Quit to DOS" is the camp's save).
      [Closed: CORRECTION 2026-12-05: the sweep's "only where no player can cast them" was wrong - Champions' gods' special spells 101-107 (and Death Knights' 101) had no entries and a player's cleric got "Not in the engine yet." (a player's report, 2026-12-04); fixed in v0.259.2.]

### Done before (from the open lists)
- [x] v0.259.0 **The Gold Box Companion's music packs - the engine's part** (Tom, 2026-12-04: PortMaster and
      Android only): `play::music_now()` (Titles / Explore / Overland / Fight, the area and script block, fights
      won) and `play::set_music_volume` (the songs' volume apart - Tom: the menu gets Music and Sound Effects
      volumes); the playsim's MUSICLOG=1. Checked in Curse (Tilverton = block 1, a won fight counted), Champions
      (its overland, a town), Darkness (a lost fight not counted; titles before the party), PoolRad, Gateway,
      Treasures, the Dark Queen (their save A's scenes). The front end's part: the PM repo.
- [x] v0.221.21 (the Dark Queen play-through, the Tower of Flame; DOSBox beside the engine on the same save):
      **the tower's level events never ran** - its step script (65, 0x8AB8) picks each level's events (the iron
      flower that ends the tower, the fire giants, the foundry, the cells ...) when script place 0x3D isn't 0, and
      the engine read the game block's byte there (always 0). The Queen's operand loader (DQK.EXE 0x40B57, cases at
      0x40BB3) answers 0x3D from the party's square on the map's plane 3 ((b & 8) >> 2 | (b & 2) >> 1 - overlay
      0x807); DOSBox at level 2's 3,4: the iron flower, the engine now the same (OpSet::queen_sq, geo::queen_bits;
      host test). The play-through then ran to THE END (the windship, Aldinanachru's celebration, Tremor).
- [x] v0.221.17 (the Dark Queen, the New Aurim palace's spy passage): **the Dark Queen's maps didn't wrap round at their
      edges** - the queen's fireplace leads to 27,24 (map 34, 28 wide), its way on is east off the edge to 0,24 and the
      stairs down at 1,24; the engine stopped the step and the party was shut in. DOSBox (the same save): east twice,
      then north, "STAIRS. GO DOWN?" - so GEO.GLB maps wrap as the DAX games' (geo::load_hlib). Host test.
- [x] v0.221.16 (the Dark Queen, the New Aurim palace; DOSBox beside the engine): **a saved game with an NPC didn't
      load in the original** ("INSERT DISK 2" / "DISK READ ERROR" - Grunschka joined). The original's own join (DOSBox,
      the same save, saved there) writes the NPC's MONCHA number at record 0xBD; the engine's record had no place for it
      on save (now 0xBD = the engine's 0x126) and lost the NPC's race and 0x5E (its whole Ext kept now). Also ADD NPC
      works the class values out again when the file's control byte is 0x80+ and the NPC has a class (Curse's facts;
      the Queen in DOSBox: Grunschka, a 25th-level fighter, 1 attack in MONCHA, 2 a round once joined - and the class
      flags). Not followed: the original gives her saves 0 0 0 0 (its rows past 18th - Game Fixes' QSaves18 already),
      the icon slot 0xC5 (6 there, the engine 0; the original loads either), movement 0x199. Checked: the engine's save
      with Grunschka loads in the original (party menu lists her). Host test. Kit: the playsim's SCRLOG, MAPREACH on
      maps past 16 x 16; autoloop.sh, obey.sh (a walk the script steers: "NOT THAT WAY").
- [x] v0.221.13 (the Dark Queen, Kristophan's gate after the Tombs; DOSBox beside the engine): **a step after a step
      script that moved or turned the party went the old way** - the gate script walks the party out east and faces it
      east; the original then takes the key's step that way (37,16 E, "There is a small house here", then "Where do you
      want to go?"), the engine stepped south from 36,16 into the wall square 36,17 and the city could not be left.
      Now the step is taken in the facing the script left (`move_dir`, every game; sweep events with EVMAP=1 old / new
      compared on every game). Kit: the playsim's "_" ticks log their texts with ALLTEXT; adv.sh saves only with
      nothing waiting (a typed question under the exploring menu was saved half done); qtalk.sh, tele.sh, hwalk.sh,
      ovpath.py, tourloop.sh.
- [x] v0.221.10 (the Dark Queen, Kristophan's dragonstrike): **a DAMAGE's lines had no words** - "NAME5" for
      "  NAME is hit FOR 5 points of Damage." (the Queen's profile had no DAMAGE words; DQK.EXE 0x4184B-0x41888 prints
      "  %s%s" + " dies. " / "  %s%s%s%s" + " is hit FOR " / " points of Damage." - DS 0x7759 / 0x776C / 0x7779).
- [x] v0.221.8 (the Dark Queen, Kristophan - Eshalla's cloak; DOSBox beside the engine): **a script's treasure
      was lost** - TREASURE's items read Darkness's ITEM0.DAX rows, which the Queen hasn't: now ITEM.DAT's row n - 1
      (`q_treasure_row`); and **the treasure menu was "Exit" alone after every fight and reward** (its View Take Pool
      / Take: / items words were Darkness's only - now the Queen's own, `dk_ui()`): every Queen treasure so far
      could not be taken. Also as the original: the chest picture (PIC 129) over the view and the place box empty;
      the reward page's words (the experience, then "the party has found treasure" on row 10), its marble frame
      and box, "Press [Return] to continue." (was a blank line); the item list in the same frame; a member who may
      train magenta in the party list. Checked palette entry by entry against DOSBox: the treasure screen, the
      reward page and the item list differ only in the engine's highlight.
- [x] v0.221.5 (the Dark Queen play-through, the Luminari lighthouse; DOSBox beside the engine on the same
      save): (1) **a door drawn alone** - a door side (piece 3 of a wall set, door bits set) is a part placed in
      the slot, and the original draws it over the set's plain wall; drawn alone the corridor showed round the
      door, and on the 16-colour boards through its dark planks (their EGA table makes them see-through - it
      looked like bars). Now so (`qview` side); 13,15 east from three facings, VGA and 16 colours. (2) **WHAT
      MENU's "WHAT DO YOU DO?" line was empty** (its word, DS 0x7791, wasn't in the profile). (3) **a hurt
      member's HP cyan**, a whole one's grey (were yellow). Same as the original: the locked door's Knock fails
      with Garin (its script tests the caster's thief level, as the original - DOSBox "remains locked").
- [x] v0.221.7 (the Dark Queen, DOSBox beside the engine - Hizden 7,15 at night, the lighthouse's door):
      (1) **the backdrop by square** (DQK.EXE 0x60AFC): a roofed square (flags 0x80) the map header's
      second triple by a pick from the door plane's bits 3 and 1, a roofless one the sky (BACK 0x22) or the
      triple's third; the night picture (+1) before 6 and from 20 o'clock - the engine drew the script's look
      everywhere (Hizden's streets had a ceiling at night; now the starry sky over grass, pixel for pixel);
      (2) **the frame's colours** by the game block's frame style 0x3A (41 + 0 / 1 / 2 / 3; 0x1339C) - always
      42 before, so the 256-colour boards' frame, marble and boxes were off (brown boxes); and a part's table
      from 0 (walls, backdrops, pictures) no longer overwrites the first 32 entries (the EGA colours, the
      frame's); (3) **the place box**: the square hidden while the game block's 0x1A is set (the lighthouse;
      0x3140F), "SEARCHING" under it with Search on (0x31524); (4) **the marble bar** above and below the
      place box (FRAME's piece 7 at rows 96 / 128 - the top one was black). Checked: the whole screen against
      DOSBox's on the 256-colour canvas, palette entry by entry - 0 entries differ at Hizden and the lighthouse
      (what's left: our menu highlight).
- [x] v0.219.3 (the PortMaster session, 2026-11-26): **spell names cut at 23 letters** - Treasures' grimoire read
      "Invisibility, 10' Radiu", "Protection From Evil, 1", "Protection From Normal"; the original (DOSBox, the
      same save, Zoltan's grimoire) shows them whole. The names' reader kept Curse's 23; now as long as the table's
      entry holds (40 at most; the Dark Queen's far names too). Darkness and Death Knights have the same long names.
- [x] v0.219.5 (the PortMaster session, 2026-11-26) **Secret's demo: the party's three were black stick figures**
      (found by the port's demo shots; the original in DOSBox beside it): Capet, Sieglinda and Averoes come by
      ADD NPC 0x33 / 0x32 / 0x34, CPIC1.DAX has no block 50 - 52, so the head / body 0 icon was composed in the
      record's colours, all 0. The original's NPC loader (GAME.OVR 0x25EEC) swaps the picture while its demo flag
      (DS 0x67E9) is set: 0x32 -> 0x4D (Vala's), 0x33 -> 0x4C (the townsman's), 0x34 -> 0x42 (the Black Circle
      wizard's). Now so (`compose_icon`); seen in the playsim's demo beside the DOSBox shots - the same three.
- [x] v0.219.1 (the PortMaster session, 2026-11-26, from an unexplained Treasures run by the port's buttons): **a
      fight the party won was taken for a flight when ONE member had run from it** (Treasures, Darkness). The
      originals' fight end sets "<>" only when the party FLED - a member running and none left okay or animated
      (Treasures GAME.OVR 0x5884 sets byte 0x72AB at a status 3, 0x59D9 clears it at any member okay / animated;
      Darkness 0x4D97; the 2026-11-17 reading had stopped at the first loop). Treasures' lair: an NPC whose morale
      broke, the others won - the script put the party back a square, the fight to do again. **The Dark Queen had
      no fight-end flags at all** (97 of its 283 COMBATs are followed by an IF): its routine is the same (DQK.EXE
      0x4B67C: flags DS 0xB2F5 - the IF handler 0x323C6 reads 0xB2DF + op - the first FOUR cleared, "<>", then
      "=" unless byte 0xC7DE; 0x4A8DE / 0x4A9CA set and clear it) - now so. Read from the three programs; seen in
      the playsim (the new TESTRAN=<members>: Treasures' lair with Kriiador running goes on to the ending). Not
      run in DOSBox. Not looked at: the Dark Queen's COMBAT with no monsters (its routine leaves all four clear).
- [x] **The same in the other games?** - answered 2026-11-26 by sweep's new `combatif` (every COMBAT with the three
      instructions after it): an IF straight after a COMBAT - Darkness 215 of 468, Treasures 63 of 272, the Dark
      Queen 97 of 283; PoolRad (246), Curse (200), Secret (261), Champions (197), Death Knights (212), Gateway
      (286): none, nor an IF within three instructions. Those six need no fight-end flags.
- [x] (2026-11-27: not rebuilt - a second ECL reader; the check skips without the file, Curse's triggers checked by
      its play-through to the end and sweep `events`) `behave` (Curse): "events: triggers" has no oracle file - oracle_events.txt's generator is not in the repo
      (lost with the old scratch, 2026-11-08?). The other 6,004 Curse checks and PoolRad's 430 pass (2026-11-26).
- [x] v0.216.2 (the PortMaster session's Treasures play-through, 2026-11-24, its ending): **Treasures' PROGRAM 5
      did nothing** - its program (GAME.OVR 0x28F4 -> ovl 0x4F +0x971, read) makes the whole party well there:
      feeblemind, blindness, the diseases and poison off, the dead with a Constitution left resurrected, the stoned
      back, every drained level restored, all hit points back for all but the dead and the gone, the unconscious
      awake - then "Press button or enter to continue" and a key. The scripts use it twice: after the demo's fight
      and at the ending ("ice hunters tend your wounds, and all are healed"). In the engine the party stayed hurt
      and that page was replaced by the next at once, unread. Now `Host::party_healed` (play.cpp `program_heal`)
      and the key. Seen in the playsim: the ending's party full again, a drained member's levels back (7 / 9 ->
      9 / 11), the page waiting with the prompt. Not seen in DOSBox (the lair's two fights would have to be won
      there); what the original says when it resurrects someone at that point is unchecked - the engine says nothing.
- [x] v0.216.1 (the PortMaster session's Treasures play-through, 2026-11-24): two faults, each set against the
      original (its routine read, then DOSBox on the engine's save):
      **Treasures trained past its last levels** - its hall stops a class at DS 0x6F92 + class (cleric 10, fighter /
      paladin / ranger / magic-user / thief 11: GAME.OVR 0x1E177); the profile named no such table, so a fighter
      with the experience went on to 12 and, with more, to 18. DOSBox: a fighter of 11th level with 1,200,000
      experience in Mirabar's hall stays 11. (The journal's tables print a 12th level for fighters and thieves; the
      program's table says 11 - the program is followed.) Characters already trained past it keep their levels.
      **Darkness's and Treasures' cloaks of protection counted with magic armour** - their routines keep a cloak's
      plus (item slot 7; Treasures: slot 5 too) as a bonus of its own, dropped with magic armour on as a ring of
      protection's (Darkness GAME.OVR 0x341DC / 0x350E1, Treasures 0x3E03D / 0x3F000); the engine summed it.
      DOSBox: the engine's save listed two clerics at AC -7 / -8 where the engine showed -8 / -9; the eight
      members' AC now agree. Those two games work a record's figures out as it is read (Treasures' Load does), so
      older saves are put right. Checks: host test (the cloak, slot 5, a cursed cloak, from behind); `behave levels`
      with the oracle's last levels from the program (lv_oracle.py). [ ] Darkness in DOSBox: a cloak of protection
      over magic armour - by its code only so far. [ ] What the original's hall SAYS to a member at the last level
      (nothing was seen on its screen; the engine says "Not Enough Experience").
- [x] v0.215.2 (Tom, 2026-11-23, Curse's Fire Knives, the Android app): **the 3D view comes back after a fight** in
      every game - the picture shown before the fight is forgotten at its start (`last_pic_id`, play_fight.inc
      `fight_start`), as Pool's already was (DOSBox); it stayed after the fight's treasure until a step redrew the
      view. "It's supposed to regenerate the view when exiting combat." [ ] Checked by code only (no game files in
      that session): a fight in Curse, Secret, Darkness, Treasures and a Krynn game when the files are here - the
      treasure's Exit shows the 3D view; a script that draws a picture after its COMBAT still shows it.
- [x] v0.215.1 (Tom, 2026-11-23, the Android app): **a tap moves the highlight to what it picks before acting**, as
      the cursor keys do - the party menu's line (`pm_sel`: tapping Modify Character left Drop Character lit while
      it asked for a character) and the menu line's word (`menu.selected`, CYD_MENU_HIGHLIGHT builds; not the Dark
      Queen's buttons). The state is the one a button player reaches; play not re-run here (no game files in that
      session) - [ ] a look on a CYD board: tap a party-menu line and a menu-line word, the highlight follows.
- [x] v0.212.0 (Tom, 2026-11-22: "fix the final cinematic to match the DOSBox behavior"): **Darkness's ending movie** -
      block 75's PROGRAM 1 now plays VACE's FINAL from the player's FINAL.ACF / FINAL.BMA as VACE.EXE does
      (`engine/vace.*`, Wait::Movie; facts: the Project's claude/vace_facts.md): Bane's avatar struck down, Phlan
      restored, Elminster's farewell, with song 3; 256 colours on the S3 / C5 boards, VACE's EGA look (two-colour
      checkerboards, the dissolve) on the classic ones; a tap ends it; then the screen drawn again and the script on
      ("AS IF FROM FAR AWAY ..."), as the original's restart. Checked against DOSBox (VGA and EGA, sound on): every
      frame pixel for pixel, 181 of 185 VGA captures among the player's states within 70 ms (the rest: half-drawn
      DOSBox captures), the EGA dissolve's order, the fades' waits (713 / 942 / 485 ms vs 718 / 955 / 490).
      Tools: tools/devkit/vace (vace_run, vace_cmp.py); host test test_vace; the playsim's Movie screen (MOVIEKEY).
- [x] Champions play-through - **COMPLETE 2026-11-23** (the Project's claude/playthrough_champions.md): GOG save
      A's party in a new game through Throtl, Gargath, Sir Dargaard's tomb, the Ogre Base, Jelek, the third
      outpost, Neraka, Sanction, Huerzyd, the Shadowpeople's tunnels, Duerghast (the Dragonlance, Skyla, Sir
      Lebaum), the flying citadels, Kernen and Myrtani's compound to "VICTORY. YOU HAVE SAVED THE GOOD ARMIES." and
      the epilogue (the major items given to the knights as the guide lists). Engine faults found: v0.212.1,
      v0.212.2, v0.214.3 (random treasure). Story fights won by the playsim's WINFIGHT: the temple altar, Jelek's
      graveyard, the dragon master (and possibly the Neraka prison / Sanction fights: the kit's Auto took the Done
      menu's Quit there - fixed). Open: Throtl's 2,6 / 4,0 / 5,1 (Strangbourn, the plate-mail soldier, the
      arrows) gave nothing when walked onto - the guide's squares or a facing?
      [2026-11-29, the scripts read: no engine fault found] Throtl's three are in the catacombs' script (block 32,
      not the town's 34) and fire in the engine on stepping INTO the squares (sweep events EVDIRS=1 EVAT=...:
      Strangbourn at 2,6, the soldier's parlay at 4,0, the arrows at 5,1 from the north); why the play-through's walk
      met none of them (an earlier visit, the way it came in) not found. Gargath (block 48): the townsman (journals 48, 26, 43) is step event 27 of the second
      dispatch table - only after the gate guards let the party go (bluffed, 4C7E = FF) and 4C5C set; a party that
      fights at the gate gets the alarm instead; tavern tales are drawn at random (56 a matter of luck). Still open:
      the Keep's (block 49) 4th-floor events - 61 of its 105 texts unreached by the one-state sweep (its floors).
      [Done 2026-11-29] The Keep is one 16 x 16 map, its floors parts of it: each square's event number read from
      the map (sweep EVMAP's new F rows) - all 17 event squares whose texts the sweep hadn't shown, stepped into
      from every side, start their events in the engine (the rest of their texts are the branches of their
      questions, and the two secret doors need a search). The Neraka prison's 13 fights and Sanction's 3
      (saves prison0 / sanction0 / sanc_guild) played again on Quick with the rule checker (FIGHTCHECK): every
      one won, 0 rule breaks - the Prison Lord's (9 evil fighters, 2 thaumaturgists) in 7 rounds, the green
      dragons' in 3.
- [x] v0.214.2 (Tom, 2026-11-22: keep the S on every walk-through wall, option 1) **Tom: secret doors on the Enhanced Map/Party Display map** (Tom, 2026-11-22: the kobold caves' marks weren't secret
      doors; then: "Don't mark secret doors only after they're found"): each passable side drawn as the area's plain
      wall has its square's step script run dry as a step that way (`ecl::Vm::probe`, the state put back - the
      playsim's SECRETCHECK: unchanged in all nine games, ASan clean); refused = a wall, else the S, shown in
      advance. The caves: 13 marks -> 10 (the three north sides at 7,4 / 8,4 / 9,4 refused while the kobolds hold
      the exits, 4C8D; they open later and are marked then); the 10 left ARE walk-through rock - checked in DOSBox
      (7,3 S, 3,4 E, 4,4 W, 5,1 N: the party steps through in the original, screens identical; 8,4 N refused in
      both). PoolRad's other maps: the Sorcerer's island 19 refused, 1 left; 4:10, 5:7 one refused each. For the
      PortMaster port: `play::map_secret` (and `geo::plain_walls`) in place of its own panel.cpp rule when the pin
      moves. Also seen (not looked into): the caves' wyvern at 15,8 - the engine shows its big picture, DOSBox the
      3D view with the sprite. The fight budget check (budgetx.sh) reads ~176 KB in every game, a 64 KB block from a
      system library among it (the PC build's, not the board's) - the measure needs that left out.
- [x] v0.216.3 (the Death Knights play-through, 2026-11-24): **a flight's runners stayed out of the next fight** -
      Running -> Okay but in_combat (0x196) left 0 after a flight, so the next fight placed none of them and counted as
      won (Soth's "won't allow you to escape" fight again: skipped, the fallen left behind). coab's cleanup sets both.
      Every game; behave matrix T8b (fails without the fix).
- [x] v0.216.4 (the same): **Resist Fire / Resist Cold did nothing in Secret, Champions, Darkness, Treasures and Death
      Knights** - their facts never named the effects (0x14 / 0x0A); each program's handler halves the damage and gives
      +3 on the save (handler tables read: Darkness 0xA7E6, Treasures 0x9E30, Knights 0xBE7E, Secret 0x87E6, Champions
      0x6B94). Host test. Death Knights' fire handler acts only when its event argument is 0 (cold's always) - the
      engine halves always; not looked into.
- [x] v0.237.1 The Dark Queen's Resist Fire / Resist Cold: DQK.EXE's handlers 0x4E084 (0x0A, cold) / 0x4E1A3 (0x14,
      fire), on hook events 6 (damage) and 0xC (saves): the damage halved and +3 on the save, kind 2 / 1 - the DAX
      games'; its facts now name them (host test). Both act only when their event argument ([bp+0xE]) is 0, as
      Death Knights' fire handler - the engine halves always (not looked into, as there).
- [x] v0.217.2 (the PortMaster session, 2026-11-25, Treasures set beside the original): **a step on Treasures'
      overland took ten minutes of its own** (a minute with Search off) besides the hours the script adds for the
      ground. The original, DOSBox, Search on, from the engine's save: 6,1 11:07 -> 7,1 22:07 -> 8,1 09:07 - whole
      hours, where the engine showed 13:07 -> 00:17 -> 12:27. In a town both add ten minutes a step (Neverwinter,
      17 steps: 19:56 -> 22:46 in both). Now no step minutes while its overland map is up (`tr_overland`). Not
      checked: Search off in the original; Gateway's overland.
- [x] v0.217.1 (Death Knights play-through, Turef): **Death Knights' CALL did nothing** - the engine took
      Darkness's CALL 1 / 2 / 3, but Knights' scripts write Curse-style addresses (its GAME.OVR 0x2AB1): CALL C01E a
      step ahead (9 uses: Turef's trapdoor never moved the party - "you slip into the next room" left it on the
      trapdoor; Kalaman's / Quazle's pushes), CALL 2DCB the 3D view again when something moved (97 uses). Host test
      test_vm_knights_call (fails without the fix).
- [x] v0.221.1 (the Dark Queen play-through, Naulidis): **the Dark Queen's fight-end flags were never set** - v0.219.1
      gave them to it, but its test was darkness_files(), which the Queen's profile doesn't set; so every COMBAT's
      "IF <>" took a win for a flight. Naulidis's dragon room at 1,22 (block 14 event 7: COMBAT, IF <>, back a
      square) put the party back after each win, the way south shut. Now hl() too. Checked: the playsim - the fight
      won, the party stays at 1,22, the room's won flag (0x9E 0x20) set; before: back at 1,21, flag clear.
- [x] v0.219.6 (the Dark Queen play-through): **Save Slot Info read the Dark Queen's position from the wrong place**
      - past its party in the QSV (0,0) - and kept 4 bits; x, y, facing are at 0x400 (the loaded position matched
      there). Not seen on a screen yet: [ ] Tom - Load / Save Which in the Dark Queen shows the slot's square.
- [x] v0.219.4 (the Dark Queen play-through, Naulidis): **the Queen's door bits read as the DAX games' locked
      doors** - in its maps a walled side is open on its low bit (1 or 3) and shut on 0 / 2 (DOSBox: 16,22 east,
      state 3, walked through; 9,19 east, state 2, not); the engine took 3 as barred and 2 as locked, so the
      workshop (the hinge for the safe hall's door) could not be reached. Naulidis's one-way sides 49 -> 4
      (geo::Map::low_bit_doors). Host test. Also: the playsim's MAPLINK takes a trailing n (a script's door with
      no question - Naulidis's strips, tools/devkit/playthrough/queen/naul_links.txt).
- [x] v0.219.2 (the Dark Queen play-through, Naulidis): **a script's move of the party kept only 4 bits of x / y** -
      right for the 16 x 16 games, wrong on the Dark Queen's bigger maps: Naulidis's arrival (11,17) put the party at
      11,1, inside the palace, past the guarded portals (OpSet::big_maps; the save slots' position line too). Host test.
- [x] v0.219.1 (the Dark Queen play-through, Naulidis): **every non-square Dark Queen map was read sideways** - GEO.GLB's
      header is height, width (the engine took width, height), so a 20 x 39 map was laid out 39 x 20: sides disagreed
      with their neighbours' everywhere (Naulidis 430 of 1501 - 49 read the right way; the same for all 9 non-square
      maps: 18, 22, 38, 46, 47, 54, 66), the party walked into pockets and out of them nowhere. Square maps (Palanthas,
      Caergoth's forest, the cave) were never affected. Found by the playsim's new MAPONEWAY; host tests.
- [x] v0.217.3 (the Dark Queen play-through, 2026-11-26): **JOURNAL n printed only the number** - the Queen's
      sentence ("This is recorded as journal entry %s.", DQK.EXE DS 0x78A1) wasn't in its profile, so the entry was
      never offered. Profile word + the %s split; host test.
- [x] v0.217.3 (the same): **the engine's Dark Queen saves with imported characters didn't load in the original**
      ("DISK READ ERROR" in DOSBox) - record byte 0x08 is the item count DQK.EXE's loader counts by, 0 for a member
      with no record of its own in the save. Also the file is now cut at the original's size, 7965 bytes (its saves
      are always that size). Checked: the engine's save of the Death Knights winners loads in the original (DOSBox,
      Load Saved Game: the party list as the original's own import). Host test.
- [x] v0.217.3 (the same, the purple worms' cave): **a fight past a map's 16th column / row was no fight** - the
      indoor field builder took every square past 15 for off the map (walls), so in the Dark Queen's 28 x 28 maps the
      field was walls but the party's row: the umber hulks shut in pockets, 15 rounds of nothing, "won" with 0
      experience. The map's own size now. Host test test_field_big_map (fails without the fix). The playsim's
      MAPPATH had the same 16 x 16 limit (walks said "no way").
- [x] v0.221.22: **the Dark Queen's import of Death Knights characters** now as the original's (DQK.EXE 0x33EC5 the
      record, 0x3497B the items, 0x34858 the effects, 0x35181 the spells): item name words, item spells / specials,
      effect numbers and spell numbers go through three switches of DQK.EXE's own, RUN from the player's program in
      engine/x86 (qimport.*, profile q_import) - before, an imported knight's Solamnic Plate read "Stone", the scrolls
      "Gaze Resistance Mage", a sword "+4 vs Giants" for "vs Reptiles", and the spells kept Death Knights' numbers.
      Also the knight's best level (0x9F; it had shown as a memorized spell at place 92), the party slot 0xC5 (the
      lowest free one, as a member joins - 0x365F1), the portrait creation picks (0xC4), the flags 0xC7 / 0xC8 as
      they were (0 / 0; creation's 2 / 2 now set by the engine's creation). Checked: the Death Knights winners
      imported by the engine and by the original (DOSBox) - every record, item and effect byte the same but 0xBC /
      0xC3, which DQK.EXE never reads. Parties imported before v0.221.22 keep their old items' numbers. Host test.
- [x] v0.221.22: **the Dark Queen's fight field drew a shut door (state 2) as a door** - its field builder (DQK.EXE
      0x2BD62) asks the step's own test: a walled side with its low door bit is a door, 0 / 2 a wall. Host test.
- [x] 2026-11-27 (the Dark Queen's open items): Caergoth's warehouse 7,13 - in and out by its north side since
      v0.219.4 (the engine); Hawkbluff's Davik "turn that didn't turn" - the kit's press swallowed by the text; the
      same keys in DOSBox and the engine (up, Return, X, right, right) give the same screens; the encounter zones
      (0x3D) of the areas played before v0.221.21 - random encounters only, no event hangs on them (scripts 14, 15,
      34, 46, 52 and the shared rest code 9F21 checked), not replayed.
- [x] v0.214.10 (the PortMaster session's Treasures play-through, 2026-11-23): **a shop's goods came up in the next
      fight's treasure** - SHOP n put them on the item list and nothing took them off when the shop was left (Ruathym:
      a 34-item treasure showed 64, the list's cap). The original (DOSBox, the same save: the shop at 8,11, Exit, the
      guards' fight): two pages, the guards' own items, 2012 experience each as the engine without the goods. Fixed in
      the VM (the list cleared as SHOP n is left); host test. Every SHOP n game (Secret on) had it.
- [x] (2026-11-27, no change: the original's shop leaves the list too - coab's CityShop never clears it, only
      CLEARMONSTERS does; the engine is the same) Curse / PoolRad shops (TREASURE then COMBAT with the shop flag): their goods stay on the list until the next
      CLEARMONSTERS - what the original does on leaving such a shop is not checked (a script that fights without
      CLEARMONSTERS after a shop would show the goods as treasure). For the session that has those games' kits.
- [x] (replaced by v0.222.0's pad, above) v0.214.0 **Tom: the overland's movement keys** (Tom, 2026-11-22): on PoolRad's wilderness the turn keys
      greyed (they do nothing there) and Turn Around a down arrow (a step south); on Champions' / Death Knights' /
      the Dark Queen's overland the turn keys show their diagonal steps (north-west / north-east) and Turn Around a
      down arrow; Darkness's overland turns, so its keys stay. `play::move_keys()` (new in play.h - the PortMaster
      port can ignore it). Seen: QEMU 4.0" on PoolRad's wilderness; the other boards and games built only.
- [x] (Tom, 2026-11-27: good to go) v0.213.2 **Tom: a fight's field after the Game menu** (Tom, 2026-11-22: PoolRad's wilderness field came back
      black): the game screen drawn again (`draw_play`) put the plain EGA palette back and the fight's colour swap
      (0 / 8, Gateway's 8) was only applied when the fight began - now again on every redraw (viewer.cpp
      `fight_colours_apply`; every game's fights, every way back to the game screen). Checked: the board builds;
      the emulator's random encounter didn't come - try it on the board. The PortMaster port keeps its menu as an
      overlay (no palette reset): not affected.
- [x] v0.214.9 (Tom, 2026-11-23: "verify that the Restoration spell and Restoration from healers/temples works
      properly with the level drain mechanics"): each game's Restoration routine RUN in Unicorn on 3000 drained
      characters (single, multi, dual-classed, the Krynn knight; tools/devkit/oracles/restore_emu.py, drain_queen.py
      restore; sweep `behave levels` ONLY=restore with RSTMAKE / RSTIN / RSTCHK) and compared field by field: PoolRad
      (GAME.OVR 0x29C5B), Curse (0x31D1D), Gateway (0x38C29), Darkness (0x2EBEC), Treasures (0x38136), Death Knights
      (0x2BF32), the Dark Queen (DQK.EXE 0x5838C) - all 0 differ now. Secret has no Restoration; Champions has the
      spell's row (cleric 7th) but no routine and no cleric reaches it. Fixed: Darkness / Treasures - with one level
      lost and the experience already past the best, the original sets the new level's start (the engine kept it);
      Death Knights - Darkness's routine was used (7 classes, Darkness's experience rows): now its own (8 classes,
      the knight's best byte, its rows, a class whose next level starts past 3,500,000 never chosen, its
      Constitution figure); the Dark Queen - its own (its class order - Darkness's routine read its best levels in the
      engine's order, its experience routine, its Constitution figure); the Darkness-family / Dark Queen temples'
      Restoration and Repair were a short version of their own (the first drained class, no Constitution part):
      now the spell's routine, as the originals' temples call it; "Drained" on the Companion: the Dark Queen's best
      levels in its own order, Death Knights' knight counted. The old Darkness model (oracles/darkness.py R11) had
      the same experience mistake - put right. Left as SPEC 12: PoolRad / Curse / Gateway's no-class-can-rise case.
- [x] (2026-11-26: the check, not the engine - the engine stops AT OR PAST a limit since v0.211.14, Tom's cheat-off rule; the check now expects that, SPEC 11 says it) Curse's `behave` classes: 9 "race 5 class 2 level 7-9 Str 16-18: may train - doesn't, the original does"
      (halfling fighters) - already so before v0.214.9 (found 2026-11-23, with PoolRad's below).
- [x] v0.214.8 (Tom, 2026-11-23: "verify the level drain mechanics ... multiclass characters and human characters
      that change class ... across the games"): each game's drain routine RUN in Unicorn on 2000 made characters
      (single, two and three classes, a human with a former class, the Krynn knight; one and two levels; dice high
      and low) and the engine's drain compared field by field - levels, former / best levels, experience, hit points
      (most, now, rolled), hit dice, drained counts, the fall (tools/devkit/oracles/emu_far.py, drain_emu.py,
      drain_queen.py; sweep `behave levels` ONLY=drain with DRAINMAKE / DRAININ / DRAINCHK). All five games with a
      drain now 0 differ: PoolRad, Darkness, Treasures, Death Knights, the Dark Queen (Curse, Secret, Gateway and
      Champions have no drain). Fixed: Darkness / Treasures - a second level drained from a character left with none
      came off the wrong class (the original keeps the first one's class); Death Knights - the hit dice after each
      level (its class values: the highest level), a level of 0 drained to 255 and its experience read signed, as the
      original; PoolRad - the drained class picked by its own experience row as the original reads it (0 past a
      class's last level, not -1: a 10th-level thief beside an 8th-level fighter lost the thief's level), its hit dice
      kept at the drained class's level (the engine's class values raised them to the highest); the Dark Queen -
      drained by PoolRad's routine until now (Pool's hit point share, drained counts, death under 2 hit dice): now its
      own (DQK.EXE 0x4F66D: Darkness's shape in its class order, its experience routine, its hit point routine
      taking), and its most hit points (Modify's bound too) take the class's own level where a dual-classed human's
      former level only picks the branch.
- [x] (2026-11-26: the same - the check now expects at-or-past; its three level-drain lines were the old hand reading, the Unicorn check is the judge) PoolRad's `behave pool` ONLY=train: "ready with the experience, the race limits" - 9 of 1098 wrong (first: race
      2, fighter, Str 16, level 6: not ready) - already so before v0.214.8 (found 2026-11-23); look at it.
- [x] v0.214.7 (the Death Knights play-through, 2026-11-23): **a level drain killed a knight with no other class**
      (Sir Strongsword, one spectre's touch: "dies from drainning"). Death Knights drained through Darkness's routine,
      which counts classes 0-6 - the knight's levels (class 7) weren't seen, so "no level left" at once; its
      experience by Darkness's rows too. Now its own (GAME.OVR 0x1D089, read): classes 0-7, the knight's best level in
      its own byte, ties to the class whose level needed more experience, its rows (204 bytes), its hit point routine
      every level (0x26E33 with 0: the knight with the fighters) and its highest-hit-points figure (0x270F4). Checks:
      sweep behave deathknights ONLY=drain (3, expected from the oracle's experience rows); Darkness's drain cases
      unchanged; the play-through's spectre fight now leaves him a level down.
- [x] v0.214.5 (the Death Knights play-through, 2026-11-23): **Vingaard's inn rooms had no Rest** - Darkness's
      "no rest here" rule (rest words 1 / 100) was applied to Death Knights, whose camp is Curse's: 1 / 100 there is
      an encounter at the rest's first step, which the inn's pre-camp script sets for Sir Thom's dream (block 33
      0x80E1; its camp-interrupted script 0x8180 gives the dream, journal 7). Without Rest the story stopped. Now
      Darkness / Treasures / the Dark Queen only. DOSBox (after v0.214.6): the original's camp in that room has Rest.
- [x] v0.214.6 (the Death Knights play-through, 2026-11-23): **the engine's Death Knights saves made in a 3D town
      didn't load in the original** ("LOADING... PLEASE WAIT" for good, then "unable to load geo from load3dMap").
      Two faults, both seen against a save the original made in Gargath (DOSBox): (1) the game area - the overland
      writes 2 to 0x7F12 before NEWECL into a town, but the original's area after it is the ECL file holding the
      block (1 there: the save's first byte and 0x7F12); the engine kept 2. Now the file's number after a script
      loads. (2) the wall pairs - the original writes (look, 0), (look, 1), then none after a LOAD PIECES; the
      engine wrote (-1, -1), (look, 1), (-1, -1), (0, 0). Checked: the engine's Vingaard save loads in the original
      (the inn room, its camp with Rest - which also confirms v0.214.5); sweep saveload Knights 0 problems; host
      tests.
- [x] v0.214.4 (the Death Knights play-through, 2026-11-23): **the Krynn overlands' diagonal steps skipped the
      terrain test** - the step scripts read the step's direction in area word 0x4BEA (Death Knights' block 17: ON
      GOSUB 0x4BEA, a neighbour test for each of the 8 ways; Champions' block 16 its coasts), which the engine never
      set: every key tested the square north, so the party walked NW / NE onto mountains. DOSBox: from 33,12 the
      original takes the NW steps to 32,11 / 31,10 and refuses the NE one onto 32,9 ("TOO HIGH"); the engine now
      the same (`step`, play.cpp). Also noted: the Darkness-family games' TREASURE has no random-item maker in
      Death Knights (its item rows only).
- [x] v0.214.3 (the Champions play-through, 2026-11-23): **Champions' random treasure made nothing** (Huerzyd's
      TREASURE 0x82 / 0x83 - the guide's random magic items): its own facts now (`kChampionsMake`, profile.cpp, from
      its roller GAME.OVR 0x2817 and create_item 0x2C92B): Secret's shape with its own dice tables, a d10 plus (10:
      +2), the ring's plus rolled with nothing against saves, the ready-made rows at DS 0x0B8A keeping their 1
      against saves, and the Krynn scrolls (`treasure::KrynnScroll`: a magic-user's by robe - a d2, Red (word 0x78) / White (0x77) -
      or a clerics', d3 spells, each a d4 level then that list's die; DS 0x428A / 0x4262 / 0x423A, 10 a level).
      Host test `test_treasure_champions`; checked in the play-through (Huerzyd's statue, trapped room, bedroom,
      the Ancient Revered One - rings, weapons, darts, scrolls of both robes). Still open: Death Knights, Darkness,
      Treasures and the Dark Queen have no random treasure facts (`random_items` null) - read each one's roller
      when its play-through gets there.
- [x] v0.212.2 (the Champions play-through, 2026-11-22): **Sir Dargaard's Test of Fear refused a knight** - its script asks field 0xCD (Champions' GAME.OVR switch: the knight's level, record 0x100) and the engine (Secret's switch) gave 0; `Vm::get` answers it from the record's knight level. Checked: the three rings of fire, "YOU HAVE CONQUERED THE TEST OF FEAR".
- [x] v0.212.1 (the Champions play-through, 2026-11-22): **the Cheats tab never opened at Champions' / Death
      Knights' outposts** - their menus run in the overland's mode (area word 0x4BE6 = 0), so kr_overland() held and
      cheat_menu_place() refused them; a script's menu there now counts as a menu town (as Curse's, v0.204.0) -
      the Trainer, Merchant, Healer and Sanctuary open at "WHERE DO YOU WISH TO GO?" and leave it as it was
      (playsim, Champions save B at the first outpost: Trainer to level 5, Merchant).
- [x] Darkness's intro movie (VACE INTRO, before the titles) - Tom, 2026-11-28: "I want what the game does in
      DOSBox": v0.226.3 plays it at every start as CONTROL.EXE does, then the titles; VACE's keys (record 13 / 14:
      the intro skippable after its logo, the ending never - read in VACE.EXE, seen in DOSBox). Tom, 2026-11-28:
      the ending ends at a SECOND tap (the first ignored) - v0.226.4. Host test (keys);
      playsim INTROPLAY=1 / INTROSHOTS=ms; the tools tap through it.
- [x] 2026-11-22 (no engine fault): the Temple of Tyr's fire elementals - see the entry below; MAPLINK / MAPDOORS.
- [x] v0.211.16 (the Darkness play-through, 2026-11-21 - played to the end): **the game never ended** - after
      Gothmenes, the fine ship's farewell ("Do you really want to leave us?" Yes, the ending's pages) ran PROGRAM 2,
      which the engine passed over, and the party stood in Phlan again. Darkness's PROGRAM 2 is "quit to DOS"
      (GAME.OVR 0x2165; Treasures' handler the same): the Play Test now ends there, as Exit to DOS (OpSet
      `program_quit`, Wait::Quit). Only Darkness's ending uses it (opscan over PoolRad, Curse, Darkness, Gateway).
      Host test both ways; the playsim's ending reaches it. The play-through's log: the Project's
      claude/playthrough_darkness.md.
- [x] v0.211.15 (the Darkness play-through, 2026-11-21; from the original's code): **training past 255 hit points
      wrapped round** - Elminster's hall left Kestrel with 3 and Selene with 0. Darkness's level-up (GAME.OVR
      0x270DD) adds the gain to the byte as it is and sets the hit points to 0 when more damage was taken than the
      new maximum: the engine now does the same (it wrapped the current hit points too), and a new Game Fix,
      **Hit Points Past 255** (Darkness, Treasures; on by default), stops the maximum at 255. The AD&D 1E
      Multi-Class Hit Points rule (ours) never goes past 255. Host test both ways; replayed in the playsim
      (six trainings, everyone 251-254 of 255).
- [x] v0.211.10 (the PortMaster session, 2026-11-20 - Tom, Darkness, the Steam release's save B: Oratisi, an elf
      fighter / magic-user / thief 5 / 9 / 12 with 500,000 experience, trained twice came out 7 / 9 / 12 with
      125,000): **a training hall trained ONE class of a multi-class and cut the experience - in every game but
      PoolRad and the Dark Queen.** That is Curse's routine (and Gateway's: "mov [bp-0xA],al" - the class needing
      the most takes the ready classes' place). Secret, Champions, Death Knights, Darkness and Treasures OR that
      class into the ready ones ("or al,[bp-0xA]"; Secret after GAME.OVR 0x21FF4, Champions 0x24F71, Death
      Knights 0x196EA, Darkness 0x18B11, Treasures after 0x1DEDC): **every ready class trains, a level each** -
      now so (`create::train_pick`). And Darkness / Treasures keep the experience unless it also passes what
      every class held needs for its next level (0x189BA, an inner loop the others lack) - Oratisi keeps 500,000.
      DOSBox, the original Darkness, the same save, twice: "will become: a level 6 Fighter and a level 10
      Magic-User", then 7 and 11, experience 500,000 both times, then not enough; hit points +5 +5 and +3 +5.
      The playsim after (TRAINTEST=3 TRAINKEEP=1 - new: on the experience they have): 5/9/12 -> 6/10/12 ->
      7/11/12, 500,000 kept, a spell learned each time, then "Not Enough Experience"; the Companion's name
      magenta before, cyan after. behave levels: Curse, Darkness, Treasures 11 passed (the others have no oracle).
- [x] v0.211.14 (the PortMaster session, 2026-11-21 - Tom: "test the actual use of the new level-cap cheat ...
      at, near, or past the level limit ... turn it on, level up and then turn the cheat back off ... across the
      games"). New check `behave levels` part `racecap` (C1 - C6; every race x class x Strength / Intelligence
      16 / 17 / 18, the hall's own choice a level at a time). It found two faults, both fixed:
      (1) **past its limit with the cheat off again, a character trained on** in PoolRad, Curse, Secret,
      Darkness, Gateway, Treasures - their limits are the originals' "level == limit" tests (nobody is past it
      there), so one level over and no limit held. Now "at or past" (`race_limited`, `gw_race_limited`); the
      limits' own values unchanged. (An over-limit character from a hacked save is stopped too, where the
      original would train it on - ours, SPEC 12 to note.) (2) **the Dark Queen: the cheat let a knight of the
      Crown pass its order's 18** (to 40). Now the cheat reads the Krynn games' race x class tables as a human
      (row 6) - Death Knights the same - so only the race's part goes.
      After: PoolRad 15 limited combinations / 150 checks, Curse 26 / 488, Secret 36 / 1,023, Darkness 30 /
      3,114, Death Knights 87 / 2,742, the Dark Queen 90 / 8,478, Gateway 16 / 157, Treasures 30 / 3,114 - 0
      wrong; Champions 19 / 193 (its limits are Curse's, by the record's race). Restoration's own limits (`restore_limited`) still "==": a
      drained over-limit character - not looked at.
- [x] v0.211.13 (the PortMaster session, 2026-11-21 - Tom: "I want to add a cheat. 'Disable Race Level Limits'"):
      `CYD_NO_RACE_LIMITS`, `Options::no_race_limits`, `create::set_race_limits`; the boards' Cheats page key "No
      Race Limits" and its settings byte (**the boards' key is compiled by CI only - not seen on a board or in
      QEMU: Tom / the CYD session to look**). Before it Tom's question - a new Darkness elf fighter / magic-user /
      thief's levels change with each reroll: the originals' (DOSBox, nine rolls: fighter 5 / 6 / 7 by Strength
      under 17 / 17 / 18, magic-user 9 / 10 by Intelligence under 17 / 17). Checked: the playsim, Darkness, the
      Steam save's Oratisi (Strength 18, Intelligence 18, 500,000) trained on - without the cheat 7 / 11 / 12 and
      "Not Enough Experience", with it (NORACE=1, new) fighter 8 then 9, then not enough (10 needs 500,001).
      Not checked: the other eight games with the cheat on (the same routine; Death Knights' and the Dark
      Queen's race tables skipped by the same test); a new character's levels with it on.
- [x] v0.211.12 (the Darkness play-through, 2026-11-21; from the original's code): **a COMBAT with no monsters (the
      treasure only) left the compare flags as they were** - in Darkness and Treasures that path runs the fight's
      end routine too (Darkness GAME.OVR 0x1443 -> overlay 0x4F entry 1 = 0x5968; Treasures 0x18EA -> 0x6636): the
      six flags cleared, then "=" ("<>" when a member is running). Kalistes' testing grounds (block 81): the drow
      ambush "... EASILY DISPATCHES THEM", then "COMBAT, IF <>, GOTO back" took the stale "<>" of the skill roll,
      moved the party back and asked again at every step - the way to the tests was shut. Now
      `OpSet::treasure_flags` (Darkness, Treasures; not Knights / Queen - not looked at). Played in the playsim:
      the ambush once, the tests, the Ward, Kalistes, the ring back to Limbo (journal 82). Host tests pass.
- [x] v0.211.11 (the PortMaster session, 2026-11-20 - Tom: "fix the 'Still open' issues"): **Game Fix "Training
      Every Class" (`kFixTrainAll`; Curse, Gateway; on by default; the LAST fix - the settings keep a bit a fix)**:
      a multi-class trains every ready class and the experience is cut as Darkness cuts it (never under what a
      class held needs next). Off: the originals' one class and its cut. Check: behave levels' new part `hall`
      (H1 the classes, H2 the experience kept; fixes on and off) - all nine games 8 of 8; it fails in Curse /
      Gateway with the fix held off (FIXOFF). The host test's Curse case both ways. The training's hit points
      "+3 every time" in the playsim: the Trainer's dice are seeded from the clock, which the playsim holds
      still - the test's, not the engine's ((best of two d10 + best of two d4 + 4) / 3 with the 1E rule: 2 - 6).
- [x] v0.211.9 (the Darkness play-through, 2026-11-21; each from the original's code): (1) **Elminster's gate
      destroyed no items** - block 18's loop at its gate runs DESTROY ITEMS (0x40) with type | 0x80 for every type
      but five; in Darkness and Treasures the handler takes type = v & 0x7F and with 0x80 only the magic ones (plus
      byte 0x32 not 0; readied ones put away first - GAME.OVR 0x22AC / 0x29F0). The engine compared the whole byte,
      so nothing matched. Now `OpSet::destroy_magic` (Darkness, Treasures; not Knights / Queen - their handlers have
      no such test). Checked in the playsim: every magic item but the spared types gone at the gate, the plain ones
      and Elminster's vault kept. (2) **A party with only charmed members standing was a win** - the fight's end
      took any okay non-NPC member as a survivor; the originals require the party's side too (coab
      CleanupPlayersStateAfterCombat's combat_team; Darkness GAME.OVR 0x4D45-0x4D7C, record 0x1EF) - every game.
      Seen at Thorne's dragons (block 34, 0x8FDF): the engine went on as won, the script set the won flag. Now the
      party is destroyed there. Fightfuzz Curse / Darkness / PoolRad (seed 41) clean, host tests. Also: Darkness's
      unconscious / dying members count as alive only when game byte 0x1C is set (the demo's block 4 alone sets
      it - the engine's demo rule already). tools/devkit/src/opscan.cpp: every use of an opcode in a game's ECL
      files (the game's own OpSet).
- [x] v0.211.5 (the PortMaster session, 2026-11-20 - Tom: "fix the faults you found during testing"): (1) **Back
      inside a treasure's "Take: Money Items Exit" left the whole treasure**, and the next Back answered "There is
      still treasure left" with No - the treasure gone (play::back, Screen::Shop: a prompted menu's own Exit word
      now; found by the port's hand_test in PoolRad and Secret, seen again through the port's buttons after the
      fix). (2) **Treasures: "9 lucky paper of Leilons"** - the original reads "9 Lucky Papers of Leilon" (DOSBox):
      an "X of Y" name takes the plural on X there (`Names::plural_before_of`). (3) navcheck's own two false alarms
      put right (a dim word's light-grey box is its highlight - Save Slot Info's empty slots; a spell list scrolled
      a line under the box): all nine games 0 failures, seed 11, 5000 actions, NFIGHT=60 - N7 with them. The
      playsim's ITEMDUMP=2 shows an item name's three words; a fight's placing is logged.
- [x] v0.211.8 (the PortMaster session, 2026-11-20): (1) **Treasures / Darkness: a fight on open ground starts 2
      map squares apart** (was: the foes among the party). The cause: the originals' sight routine (Treasures
      GAME.OVR 0x77AF, Darkness 0x69BA) - where the place has no 3D view, and on Treasures' overland (game byte
      0x3F = 1), it answers 2 AND sets the encounter's range (game byte 0x37) to 2, after SETUP MONSTER stored the
      script's - so the script's range 0 never counts there (`Vm::open_ground`). Seen in DOSBox (Treasures'
      overland, "ENEMIES ATTACK!": nearest foe at Range 12) and in the playsim after (the foes off the first
      screen, nearest 13). Death Knights and the Dark Queen: their routines not read - unchanged. (2) **Aim's Next /
      Prev in the Darkness-type games, a weapon's**: the fighter itself, then the foes it can attack, nearest
      first - never its own side (DOSBox, Treasures, a sling: self, foes at 12 13 14 15 16, self; ours went to
      the ally beside it). None in reach: every foe (our choice - the original not seen there). Checked: navcheck
      and fightfuzz, Darkness and Treasures, 0 problems; host tests.
- [x] v0.234.0 Treasures: the Leilon potion - the walkthrough's "very useful potion ... after one of these
      battles" (Leilon's six fixed fights behind hidden doors): Leilon's block (area 1, ECL 20) gives it at
      0x93BA - monsters 0x1E / 0x35, TREASURE item 0x97, a "Potion" (the playsim: GROUNDNAMES=1 RUNAT=93BA).
      The engine drops it; the play-through hadn't fought that one.
- [x] v0.234.1 Treasures: the overland fight's nearest foe at Range 13 in ours where the original showed 12 -
      compared like for like in DOSBox (Tom, 2026-11-29): five ogres (MON1 32) forced into the overland script's
      tables (playsim POKE of 9D13 / 9DBB, RUNAT=80F1; the original from the same save): the original's ogres
      stand at columns 34-38, row 23, Frazzle's ranges 16 16 17 17 (the fifth out of sight); ours the same
      squares, RANGES=1 15 16 16 17 17. The placement is the original's (GAME.OVR 0xD898 transcribed,
      /tmp/claude-0/t76/py/gen.py, gives the engine's squares); the 12 / 13 came from different monsters.
      Darkness's outdoor fights: look at one beside the original (open).
- [x] v0.234.1 Treasures / Darkness: old age's texts seen in DOSBox (a member aged past 120 by Haste): the death
      steps (strain / crumples / grief) at row 14 with a key each - as ours; "is looking very old" (GAME.OVR
      0x3F993, Darkness 0xec:0x84) is the panel's message - cleared from row 10, the name row 10, the text row
      11 in colour 10, NO key: ours waited for one (play_fight.inc old_age_next). Tools: tools/devkit/dosbox
      (dosrun.sh, live.sh, live_start.sh).
- [x] v0.211.4 (Tom, 2026-11-20, Gateway's first fight on the PortMaster port): **a fight's Speed menu.** (1) After
      Faster the highlight went back to the first word - Slower in Gateway's order - so the next press undid it: the
      prompt's number ("GameSpeed (4) :") made each speed a new menu to the kept-place rule. A prompt's numbers no
      longer count (hl_sig), and a menu shown again under the same prompt with a word come or gone keeps the word
      picked last (Aim's Prev while Target comes and goes). (2) Speed's Exit built the Done menu, which the games
      with Speed on the fight menu itself don't have (Darkness, Gateway, Treasures, Krynn): an empty menu line
      until a cursor key. Now back to the fight menu there (speed_exit). navcheck has rule N7 for it (a fight
      waiting at a menu with no words): the old build fails it in Darkness, the new passes Curse, Darkness,
      Gateway, Treasures (seed 11, 5000 actions, NFIGHT=60). **Companion** (Tom, 2026-11-20): a class that can
      train magenta (was yellow), the member's name magenta too (the chosen one stays white).
- [x] (they were navcheck's own false alarms, put right in v0.211.5 - all nine games 0 failures then; run again 2026-11-26, Curse and Darkness, seed 11, 5000 actions: 0) navcheck, found while checking the above and there before it (the build before fails the same): Curse's and
      Darkness's "Save Which Game" - N1 / N3 / N5 (the word moved to isn't lit; Select not on the highlight) - and
      Darkness's "Choose Spell" N4 (Down leaves the lit line). To look at: the check against Save Slot Info's
      screen, or a real fault. navcheck not yet run on PoolRad, Secret, Champions, Knights, Queen for N7.
- [x] v0.211.3 (the PortMaster session's Treasures play-through, 2026-11-20; each checked against the original in
      DOSBox): **Treasures' overland.** (1) A save made on the overland kept the last town's wall blocks where the
      original keeps the overland map's number (save byte 0x407): loaded, the engine drew a 3D view with a noise
      floor in the map's place and Area showed wall lines; the ORIGINAL stopped at "No #13 in OVER.DAX" on such a
      save. Now the map's number is kept (load_look / load_slot), and an old save of ours is mended as it loads (the
      map's own number when OVER.DAX has no such block) - the original loads the new save and shows the same map.
      (2) Overland fights were built from the 3D map (its walls are the rivers) and drawn with WILDCOM's pictures:
      every square a river bank. Now outdoors, as the original (grass, rocks, bushes, trees). (3) The overland's menu
      had Area; the original's is "Move Cast View Encamp Search Look".
- [x] Treasures, from the same play-through: the overland start (ours no longer next to the party since
      v0.211.8 - the open item above) and the Leilon potion (v0.234.0, above).
- [x] v0.211.2 (the Secret play-through, 2026-11-20, the Black Circle HQ's door at 8,7): **Secret's locked doors
      stopped the party without a word** - its profile had no door words (the menu's words empty = the originals'
      no-choice case), so Bash / Pick / Knock were never offered. Now its GAME.OVR's "Bash" ... "Locked. " (0x19C6E
      on; Knock 0x1F): "Locked. Bash Pick Exit" there, Bash opened it (the alarm), Pick by a thief. Every game checked
      (tools/devkit/doors): Curse, PoolRad, Champions, Gateway had theirs; Darkness has locked sides but no such words
      in its program; Knights / Treasures no locked sides; Queen's HLIB maps not scanned.
- [x] 2026-11-22 (no engine fault): Darkness, the Temple of Tyr's basement (block 54, 0x941B, the fire elementals
      for the Spirit Flame) ended by the 15-round rule with the sides across a wall line - the play-through had run
      the event by hand (RUNAT) at 7,13, so the fight got 7,13's battlefield: the walk found "no way" to 12,8 (the
      second basement is reached by the stairs on 0,8's south side, a script's). Walked in properly (0,8 S, Yes,
      12,8 from the west; also from the south and east, every facing) the fight is won in round 3 (three seeds).
      Kit: playsim MAPLINK (stairs in MAPPATH), MAPDOORS; README.
- [x] v0.211.7 (the Darkness play-through, 2026-11-21, the Silver Blades cave's Worldstone): **Darkness's fights
      left the scripts' compare flags as the compare before them** - its fight end sets "=" (or "<>" by its byte
      0x7FF5) at DS 0xB01E (GAME.OVR 0x596E - the same routine as Treasures' 0x6644, done in v0.208.4 for Treasures
      alone), so every "COMBAT, IF <>" took a win for a flight: the Worldstone, the Tyrant's Flame, Lindenwood,
      the Vaasans' breach - none of their texts and flags after the fight. Now Darkness too (only these two
      programs have that routine - checked by its bytes in all nine). Checked: playsim - the four items, Vala's
      four-item speech, the Vaasan breach won (spells ticked), the cave's flags 01AB 0x80 / 019E bit 4.
      Also (the kit): playsim QASPELLS works for the moves' fights too, not only RUNAT.
- [x] v0.211.6 (the Darkness play-through, 2026-11-21, Phlan's Traitor's Gate): **Darkness's / Treasures' scripts
      never heard that a step went off the map's edge** - their game block's +0x20 (script word 0x21; GAME.OVR
      Darkness 0xD597-0xD612, Treasures 0xE89D: 0 each step, 1 when the step leaves the 16 x 16 map) was Curse's
      0x7ED5 in the engine with no Darkness place, so it read 0. Phlan's step script swaps its two maps by it
      (map 16 / 17): the party wrapped round map 16 and could never reach Kuto's Gate (Sasha, the start of the
      game). 15 of Darkness's blocks test it (Phlan, Zhentil Keep, the farmhouse, the steading, the fortress, the
      Red Tower, Myth Drannor, the drow, Kalistes' web ...). Now dk_addr 0x7ED5 -> 0x21. Checked: playsim, Traitor's
      Gate to map 17, a save there loads map 17, Kuto's Gate -> Sasha -> Bane -> Limbo. Treasures' scripts not
      walked yet.
- [x] Secret play-through (Tom, 2026-11-19; COMPLETE 2026-11-22: the Dreadlord won (WINFIGHT) -> Vala's "still feels
      cold" -> the hidden chamber at 1,2 walked to (its secret door found, Explore room) -> the medusae / golems
      (WINFIGHT) -> the gem shattered, the spirits, "A GATE BEGINS TO GLOW" -> the gate at 0,0 (Yes) to the portals
      (block 33) - the end the guides give; no engine fault; the Project's claude/playthrough_secret.md): New Verdigris, the Well,
      the Ruins' dragons and bier, the Black Circle HQ under way; then the Temple of Tyr, the mines, dungeon,
      crevasses, castle, Eldamar. Secret has NO ending program (2026-11-20: every ECL1-3 block
      disassembled - its only PROGRAMs are 3 and 0; after Eldamar's gem the game goes on, as the guides
      say) - no `won` entry needed. Checked by hand there: the riddles (typed answer, any case; a wrong
      one to the Well), the Brass Key only with the Amulet (4C53), the staff chain (4C84 = FF, Derf).
      2026-11-21: the drider base (Sir Deric's three answers, joins / leaves at Stiffbeard, the elf's
      talisman and the shimmering walls, the golem's "DREADLORD", journals 3 / 23 / 58 / 70, a drider
      fight), the keys (Silver after the pyrohydras, Gold after the purple worms, NACACIA), the frost
      giants' gate, Oswulf's spirit (journal 56, his weapons; no staff = pushed back), the castle gate
      and its three key doors (each opens to a different metal's key - the original's puzzle). Open:
      the Dreadlord fight never won on Quick (10 storm giants' bolts + 6 Banite priests wipe even a
      255-HP party; QASPELLS=1 casters too) - by the rules, not a fault; the after-fight path checked
      by its flags.
- [x] v0.211.1 (the PortMaster session; Tom, 2026-11-18: Treasures' first fight - black floor, a few wall pieces): since
      v0.203.12 (Gateway's maze fights, 2026-11-17) the fight's view-limits block stood between the indoor builder and its
      "else" chain, so in EVERY game but Gateway an outdoor field was built over every indoor fight (Curse's dungeon fights
      in a wood, Treasures' / Darkness's floors black) and Gateway's wilderness fights got no field at all. The block moved
      after the builders. Seen in the playsim (VGA=1 and EGA): Treasures save A RUNAT 874D, Curse save A RUNAT 8AC2 -
      indoors again. NOT checked: the other games one by one, Gateway's wilderness; the battlefield survey
      (tools/devkit/fieldsurvey) should be run again on every game.
- [x] v0.252.2 **Character Editor's No Limits** (Tom, 2026-11-30, after the limits tests - docs/character_editor.md):
      No Limits = stats 3-25 (18/xx 0-100), levels to the game's last, experience 2,000,000,000, age ten years under the race's
      greatest (else 60,000), hit points 225 and coins 60,000 - a buffer under the byte / word so the game's own
      additions (Aid, a treasure) never wrap. Game limits' coins 60,000 too.
- [x] **The AD&D 1E books** (Tom uploaded them 2026-11-23: the Project's "1st Edition.zip" - PHB, DMG, Unearthed
      Arcana, Premium Editions; unzip to scratch /tmp/claude-0/books, pdftotext): level drain / Restoration done
      against them (the Project's claude/drain_restore_facts.md, with pages). Claude, next: every AD&D 1E Rules
      switch (Magic Missile, Multi-Class Hit Points, Thrown Weapons, Magic Items, Age with Time, Power Word Kill,
      Protection from Evil, Raising the Dead) and the Game Fixes' "AD&D" versions checked against the books' pages.
      Done 2026-11-27 (v0.222.0): Magic Missile PHB p.67 (2 at 3rd, 3 at 5th - as the rule), Multi-Class Hit Points
      PHB p.19 (the dice summed, Constitution, divided), Magic Items DMG p.124 / p.165 (Flame Tongue +1, +2 / +3 / +4),
      Age with Time DMG p.13, Power Word Kill PHB p.93, Protection from Evil PHB p.44 / p.47 - as the rules. WRONG and
      corrected: Thrown Weapons gave Strength's damage - DMG p.64: Strength's to-hit and damage don't apply to missiles
      (Dexterity's to-hit does), PHB p.9: Strength's adjustments are for melee - now no Strength when thrown (a
      dagger / hand axe / spear too); Raising the Dead made raising free - PHB p.12: "each such revivification reduces
      the character's constitution score by 1" - now a point for every raising (Resurrection, Darkness's Repair,
      Treasures' PROGRAM 5 too) and no temple hit-point cut. The one Game Fix that said "as AD&D says", Paladins'
      Casting (paladin level - 8): not in the 1E books (PHB p.24's table only) - its help now says Curse's and
      PoolRad's code. Not checked: the other Game Fixes (they follow the originals' own code, not the books).
- [x] (v0.222.1, Tom 2026-11-27: "we're not implementing the constitution point loss ... or the # of times
      limit ... ignore the Constitution resurrection survival roll") Raising the Dead: back to free - no
      Constitution, no hit points, no limit, always works.
- [x] v0.222.1 (Tom, 2026-11-27): **Thrown Strength** - the Strength damage on thrown weapons is an Enhancement
      now (Settings key, on by default; `rules::kEnhThrownStr`, `Options::thrown_str`), AD&D 1E's Thrown Weapons
      only Dexterity (DMG p.64). Checks: behave matrix PoolRad / Curse (darts, a thrown dagger).
- [x] v0.222.1 (Tom, 2026-11-27: "Paladins start getting Cleric spells at Paladin level 9. Adhere to the spell level
      table found in the PHB p 24"): checked in every game - sweep `behave levels` L6 trains a paladin to its last
      level and compares its cleric slots 1-4 with PHB p.24's Paladins Table II: Curse (to 11), Secret (15),
      Darkness (40), Gateway (8), Treasures (11), Champions (8), Death Knights (12), the Dark Queen (12) all match
      already (none before 9th, 1 at 9th, 2 at 10th, 2/1 at 11th ...); PoolRad has no paladins. No change. Its
      casting level stays paladin level - 8 (9th casts as a 1st-level cleric).
- [x] v0.210.5 (Tom, 2026-11-18 12:57, Death Knights' camp, Cinder): (1) memorizing Magic Missiles
      past the 1st-level slots dropped the 2nd / 3rd-level counts - the moon's extra spells (Cinder's
      robe's moon full: 2, shared by levels 1-5) were added into every level's count. The original
      (DOSBox, Celeste) shows the slots' counts alone and the extras on a line of their own, "Bonus : 2",
      gone once used (`kBonusSpells`: Death Knights, Champions, the Dark Queen - only Death Knights seen).
      (2) the list before memorizing: the original asks "spells OK? Keep Exit" (not Yes No) over a list
      with each spell once and its count - "*CURE LIGHT WOUNDS (2)" - and a lit line Up / Down move (the
      window's page turns as it passes the edge) - so the original has no overflow and joins them; now
      the engine's too (`sl.confirming`, `kSpellsKeep`). Tom asked "Magic Missile x5": the original's own
      "(5)" kept. Checked: playsim (Celeste, every spell twice), navcheck Knights (YesNo probed, 0 failures).
      Found, NOT fixed yet: the original lists Celeste's god-given spell under "SPECIAL" (Charm Person,
      "Special : 1" in the counts) - the engine shows neither, so a Death Knights character can't memorize
      its special spells (Claude: next). Darkness / Treasures (the same family) not looked at.
      [2026-11-29: the specials fixed in v0.210.7 (the item below) - listed, counted and memorized.]
- [x] Tom (2026-11-18): the Dark Queen's spell lists - answered: Next / Prev plus line scrolling, as every
      game's (v0.210.9).
- [x] v0.210.1 (Tom, 2026-11-18, four reports): (1) **Modify Character** - a Krynn knight's 18(xx) went to
      plain 18 (the knight wasn't a fighter type: every original's code - Curse 0x22F40, Champions 0x2332B,
      Death Knights 0x17F24, the Dark Queen 0x3E30B - gives 18/xx to its fighter types, the Krynn knight
      too; and 17 -> 18 comes first, then 18(01) - the engine went 17 -> 18(01)); Constitution and hit points
      take ONE bound at a time as the originals (Con up: raised to the least only; Con down / HP up: no more
      than the most; HP down: no less than the least) - Con 17 -> 18 no longer pulls a premade's 134 to the
      most; the Dark Queen's own bounds (0x3DF5E least, ovl 0xB +0x354B most; Champions' were used - 96 for
      a knight past his dice) - Roland-type knight 11 at Con 18: most 144; its Modify hit points drawn where
      its View draws them (a column left, a grey digit after). Checks: toggles M6-M9 in all nine games.
      Found: the Dark Queen's most gives a FIGHTER d8 a level below the dice (its code shares the neutral
      cleric's line) - kept as the original; a Game Fix candidate. (2) **Death Knights' start camp** (PROGRAM
      9 over its region map): the camp's own screen - PIC 59 and the party list (DOSBox), the map back when
      it breaks; Magic / View screens no longer stay up. Champions' overland camp the same (Krynn only;
      Curse's wilderness camp over its map not changed - to check in DOSBox). (3) **Death Knights' fight
      icons**: colour 8 drawn black (the nightmares' bodies, every icon's outlines - DOSBox, the first
      fight); the field's grey kept. (4) The moving fighters' "corrupted" squares: not reproduced in the
      playsim (canvas and LCD frames identical, every step a full redraw) - most likely the nightmares'
      bodies, grey on the grey ground, looked like broken tiles; Tom: look again.
- [x] v0.208.1 (the PortMaster session's Treasures play-through, 2026-11-17): Treasures' scripts that wait for
      a spell (Llorkh's dungeon, the two Siulajias: "Cast") never heard of one - the original puts the spell
      chosen in the Cast list into game byte 0x4A (script word 0x4B) and, when the script had set it to 0xFF,
      runs the square's script again as the list closes (GAME.OVR 0x11EF2, 0xEC11; the camp breaks for it:
      0x12B37, 0x14765). Now so (`cast_noted`, `cast_event`). Read from the original's code and played in the
      playsim (Dispel Magic: the false Siulajia shows herself, her guards' fight, journal 24 and 19, Siulajia
      joins); not run in DOSBox. Only Treasures has that code (Darkness: no such byte test; Death Knights not
      looked at). The playsim's LEARN=m:ids (a spell book's stand-in for training's picks).
- [x] v0.208.4 (the PortMaster session's Treasures play-through, 2026-11-17): **Treasures - Llorkh could not be
      finished.** Its scripts go "COMBAT, IF <>, GOTO back to the last square" (the giant skeleton, Geildarr):
      the original's fight end clears the six compare flags and sets "=" - or "<>" when a member of the party
      ran (GAME.OVR 0x5884: status 3 -> byte 0x72AB; 0x6645 / 0x6684 / 0x670A; the IF handler 0x113B reads
      DS 0xA712 + op - 0x16). The engine left the flags of the compare before the fight, so every win was
      taken for a flight: the skeleton's fight came again at each visit and Geildarr was never met. Now
      `Vm::fight_flags` at end_fight (variant.tr). Read from the code, played in the playsim: the skeleton,
      "Thanks ...", Geildarr's guards, Milzorr's congratulations, journal 11 and 10. Not run in DOSBox.
- [x] (answered 2026-11-26, the file's top) **The same in the other games?** (2026-11-17; Darkness done v0.211.7 - its routine is Treasures', byte for byte) Does each original's fight end set the compare flags, and
      do its scripts test them straight after COMBAT? Looked at: Treasures only. To do: Darkness, Death
      Knights, the Dark Queen (the same program family), then Gateway / Champions / Secret / Curse / PoolRad
      - find each one's IF handler's flag bytes and who writes them; scan every script for COMBAT followed
      by an IF with no compare between.
- [x] **Menu rework** - v0.209.0 (Tom, 2026-11-17: "Go ahead with the whole lot"; SPEC 5c, CLAUDE.md
      "The menus"). Checked: every page drawn and tapped in QEMU on 480x320 (4.0" S3) and 320x240 (5.0"),
      Home and in a game; host test of the switch tables; behave suites all nine games; economy T3
      (Coin Exchange). Tom: try it on a board - the pages, Back / arrows, Original Games on and off
      again (your set comes back), a Game Fix / 1E rule switched off by itself.
      (The plan as decided:) Every page up to 8 keys (2 x 4), Back in one bottom corner (Back to Game on the top
      page), < > in the other. Top (in game, the Game key): Display (Brightness, Right Handed / Left Handed,
      Rotate 180, Invert, Swap Red/Blue, Recalibrate Touch, Enhanced Map/Party Display Strip), Audio (today's sounds page as
      is), Game Play (Original Games; Enhancements: Game Font, Show Rolls, Enhanced Map/Party Display Views, Savegame Info,
      Auto Join Items, Keep Memorizing, Camp Fix, More Characters, Icon Portrait, Icon Gallery, Large Icon;
      AD&D 1E Rules: Magic Missile, Multi-Class HP, Thrown Weapons, Magic Items, Coin Exchange, Age with
      Time, Power Word Kill, Protection from Evil; Game Fixes by game: Every Game, PoolRad ... Queen),
      Journal (the entries viewer only), Cheats (Healer, Merchant, Sanctuary, Trainer, Max HP), Quick
      Actions (On / Off at its page's top), System (Rescan Card, Device Info - our version, the game's
      release Steam / GOG / unknown, what we know of the board / handheld; Card Log, Restart Log, Error
      Log, Memory Log, Send Logs), Exit Game (one tap, no question). Gone: the Cheats Tab switch, Asset
      Viewer 1.5x, a game's page (Play / Settings / Dev Tools) - Home's tap starts the game.
      Original Games turns the cheats OFF (not the Cheats menu); each can be turned on again with it on.
      Coin Exchange (new behaviour): any purchase pays from any mix of coins, and Pool at a Merchant /
      Healer / other paid service changes the coins; Share gives back the highest denominations.
      Done (v0.208.5): the AD&D 1E Rules switches exist (Settings keys Thrown Weapons, Raising the Dead;
      `rules::adnd`) - Thrown Weapons (darts / javelins Dex to hit, Str damage; dagger / hand axe / spear
      Str in melee, Dex to hit thrown) and no Constitution cost for Raise Dead / Resurrection. The other
      1E rules still under Game Fixes (Magic Missile, multi-class HP, Magic Items, Coin Exchange, Age with
      Time, Power Word Kill, Protection from Evil) move to their own switches with the menu rework.
      Cheats (Tom, 2026-11-17): the Cheats page fires the cheats (Healer, Merchant, ...); its switches
      (Max Hit Points) are what Original Games turns off - the page itself stays.
      For the PortMaster session: the PDF viewer of the games' journal PDFs is the port's alone (Tom).
      Also for it (v0.209.0): play::Options has `fixes_off` (bit = rules::Fix), `adnd` (uint16, rules::Adnd
      bits) and `keep_mem`; the old fields still work (all switches on by default). rules::fix_info /
      adnd_info give each switch's name, games and help for the port's own Settings.
- [x] **Toggle checks** (Tom, 2026-11-17: "check each toggle and verify its effect in each
      game ... I have announced this repo and the PortMaster repo on reddit"; 2026-11-27: not before every
      release - the full run only when Tom asks, else only the switches a change touches). v0.210.0: every Game Fix /
      AD&D 1E Rule / engine Enhancement held off by itself in every game's suites (tools/devkit/toggles.sh,
      toggles_each.sh, toggles.py - the engine reports the switches each check asked: TOGGLEMAP), the
      Enhancements both ways (`behave toggles`, E1-E8), probes for the switches no check reached (`behave
      toggles` X1-X17, matrix's Flasks of Oil / Held Mid-Step / Harm / Cleric's XP / Stirge / Heal), the host
      tests with each switch off (toggles_host.sh), Original Games on / off in QEMU (help text, every page off,
      the set back). Found and fixed: games masks short of the code (Secret's Own List, Cleric's XP, Remove
      Curse, Power Word Blind / Kill, Dragon Fear, Bulette - Treasures / Queen / Secret too), masks too wide
      (Hit Points a Level, Harm, Paladins' Casting), Treasures' flask of oil never burned (its type 87).
      v0.210.1: Monster Summoning (matrix, Darkness), Bounced Bolt (matrix, all nine), Magic Items (X19,
      PoolRad), the temple's Raise Dead (X18, all nine) - each failing with its switch held off; Companion
      Views (4.0" QEMU: the panel's tap cycles Map / Party on, nothing off) and Large Icon (5.0" QEMU: the
      editor's big preview on, none off) by screenshots. Host tests only still: Race Checks, Who Has It
      Memorized, Charm After a Fight, Script Clock, Healing the Dead, DAMAGE Saves, Age with Time (script /
      fight code the host tests run with each game's variant).
- [x] (v0.210.1: as their GAME.OVR routines, check X18 in every game) Raising the Dead at Curse's / PoolRad's / Gateway's temple (found by the toggle checks, v0.210.0): the
      engine's Curse-type temple Raise (rules::apply_cure kRaiseDead) takes no Constitution with the 1E rule
      off either, while the switch's help says the originals take a point at a temple too. Secret's and
      Darkness's temples do (their facts); read Curse's / PoolRad's temple routine in GAME.OVR and follow it.
      PoolRad has no camp Raise Dead (its clerics' spells stop below it).
- [x] (2026-11-28: Secret has NO outdoor builder - GAME.OVR 0xF411 loads DungCom and builds from the 3D map
      when game word +0x1CC (0x4BE6) is set, else calls 0xF3FE, an empty routine; no WILDCOM.DAX in its files;
      every fight of the play-through was indoors. The engine's plain grass stays for a field the original
      leaves as the memory held.) Secret's outdoor fight field (v0.209.1): Secret has no terrain table in our facts, and the engine read
      its flags from leftover memory (behave secret failed when the run's folder path was longer - found by
      the toggle checks). Now no flags (plain grass, the default scatter). Check Secret's own outdoor
      builder in its GAME.OVR (Darkness's reads DS 0x097C[15]): which flags, if any, it uses.
- [x] (v0.234.0: the page is "LORDSMAN goes down" / "LORDSMAN is killed" - after a hit the dead's name again
      and "is killed", as every original (PoolRad ovr14 +0x550 and the rest; play_fight.inc); the log of the time
      printed two lines of three.) Treasures play-through leftovers (2026-11-17): a fight page read "LORDSMAN goes down LORDSMAN" /
      "COCKATRICE goes down COCKATRICE" in the playsim's PAGELOG (two pages joined, or a wrong second line?);
      "INVISIBILITY, 10' RADIU" in the spell book list (cut at the frame - the original's?). [the engine's: fixed v0.219.3]
- [x] **Pools of Darkness: a NEW game hung after Rolf's tour** (found by the
      PortMaster port's new-game test, 2026-11-16; v0.203.7): the party
      stood outside the 3D view - no map loaded, a black view, no exploring
      menu, nothing to press. Its scripts never set the mode (area byte
      0x21 / vm 0x4BE6) and `Vm::init_script` leaves it to the saves, so a
      new game had it 0 and LOAD FILES passed the map over. A new game of
      Darkness starts in 3D now (`play::open`, as Death Knights'). Checked:
      the playsim's `GAME=4 NEWGAME=1` - map 16 loads, the tour ends at 2,6
      W, the party walks; the port with six made characters. NOT checked
      against the original in DOSBox (where its program sets the byte) -
      Tom / the CYD session: if a new Darkness game has ever worked on a
      board for you, say so (then something else changed).
- [x] (done - Tom, 2026-11-29) Music (v0.197.0, Tom 2026-11-14: "convert the adlib music into wave
      files ... during the sd card scanning"): flash, tap Rescan (or just
      start: a card scanned before renders the songs first, "Preparing
      Music") - Darkness 8 songs, Death Knights 7, Gateway and Treasures 1
      each; each line in the scan log says how long it took. Listen at
      Darkness's / Death Knights' / Gateway's / Treasures' titles and in
      Darkness's opening story (new game: "WELCOME, MY FRIENDS..."). A
      sound effect (a step) stops the music, as in the originals. Settings'
      Music turns it off. Question: on by default on the classic boards
      too? v0.198.0 (Tom: "16-bit 22kHz maybe?"): the files are 16-bit
      22 kHz now (the next start renders them again), played 16-bit on
      the S3 / C5 / 5.0" boards, 8-bit on the DAC boards.
      v0.199.0: the Dark Queen's 8 songs (its title; the scripts' jingles,
      e.g. "UNSEEN MAGICKS POUR INTO CAPTAIN DAENOR...") and Champions'
      title tune (stops when the demo starts, as the original) - the
      next start renders them ("Preparing Music"). Sound / music is
      complete for the PortMaster port (see the Claude item below).
- [x] 2.8" ILI9341: no sound (Tom, 2026-11-08) - silent in Classic-Games /
      Classic-Arcade too, the 3.2" and 2.8" ST7789 fine. v0.179.2: GPIO 4 (the red LED's pin)
      is the amplifier's enable on the 2.8" ILI9341 only (v0.179.1 had both), low from Play's start (a
      CYD with the same silence played once 4 was low - CYD issue #372). Tom:
      flash v0.179.2 and listen; the red LED on the back lights while playing.
      Tom, 2026-11-08: v0.179.1 plays sound on his 2.8" ILI9341 - fixed.
- [x] (closed 2026-11-27: superseded by PoolRad's play-through to the end - the Project's claude/playthrough_poolrad.md) Try (2026-11-01, not pushed yet): Pool's camp Fix (a hurt party,
      a cleric with Cure Light Wounds); the Game menu's Cheats tab -
      Healer (the temple's cures free), Merchant (every shop's goods,
      Next / Prev through them; Curse's half price), Sanctuary (a rest in
      Phlan's slums the watch can't break). Cheats work at the exploring
      menu only; Settings - Cheats Tab Off hides the tab.
- [x] Spell lists open on the first spell with Memorize lit, the highlight stays after Memorize, "Memorize these spells?" on Yes, Pool's rest menu lit by whole words, a menu left by Exit starts on its first word (the shop's Buy) - Tom, 2026-10-31 (v0.161.2)
- [x] (2026-11-29) Claude: the Savage Frontier and Krynn SNEG journal PDFs (Project
      zips) through `journal::make_book` on the PC - their sections
      (Introduction, tavern tales) checked against pdftotext, as done
      for Pool / Curse / Secret / Darkness. Champions done 2026-11-29 (tools/devkit/tools/jbook t): entries 1-88
      and tales 1-57 all found; every section's text in pdftotext's (the PDF's check-box glyphs read as letters,
      "L7 Journal Entry 1", as pdftotext does); left: the map entries' label words (13, 23, 45, 63, 72, 81, 86 -
      the Companion's pictures stand for them), a map key's words at two entries' ends (44 "KEY 35 --- a~~",
      73 "KRYNN'S BLOOD KEY"). Gateway, Treasures, Death Knights, the Dark Queen 2026-11-29 (jbook t / b, jcmp.py):
      every numbered entry found (62, 83, 65, 67 - entry 13 isn't in the Death Knights or Dark Queen book at all;
      none of the four has numbered tavern tales); their entries come from the Companion's Game.dat (all there:
      62 / 83 / 65 / 68), the book adds only the Introductions - Gateway's clean, Treasures' OCR slips put right by
      journal_fixes ("part}'1", "Uorkh"), the Dark Queen's shown as its page's picture (fix_picture, 2026-11-26).
      The rest of the sections differ from pdftotext only by the columns' order. Seen, unused: the book's Death
      Knights entry 10 stops after "Welcome to our city" (the line's period on its own baseline); Game.dat's entry
      10 is the one shown and BOOK.TXT has the whole text.
- [x] (closed 2026-11-27, Tom: done - both played through) Keep play testing Pool of Radiance and Curse; report anything that
      plays differently from the originals. New in v0.89.0 for Pool:
      potions / wands / the Manual, Gauntlets of Ogre Power, the cloaks
      and rings - worth a look.
- [x] Decided (Tom, 2026-10-31): a one-choice "PRESS ENTER TO CONTINUE"
      goes on with any key or a tap (movement keys too), unlike the
      original; after a script moves the party the position line shows
      the new square at once (the original shows the old one). SPEC 12.
- [x] Quick Actions' Spells column (2026-11-09, Tom: "I could have sworn
      that Quick casted spells"): it does - with the fight's Magic On
      (Alt-M; off at every fight's start), in all nine games (each AI's
      spell gate; DOSBox: Curse, PoolRad). Spells ticked = Magic On for
      that character: Quick casts its memorized spells (not pushed yet).
- [x] Tom: Spells starts UNTICKED (the originals start every fight with
      Magic Off) - Tom, 2026-11-09: keep it ("matches the original game's
      behavior"; players come to the tab to change that).
- [x] Quick Actions for the party's NPCs (Tom, 2026-11-09): every party
      member on the tab, NPCs marked; theirs start at the originals' AI
      (all but Bandage First, Spells ticked) - unticking limits them.
- [x] Tom: the Quick tab shows one character's switches at a time - Tom,
      2026-11-09: no "All Characters" key (the tab is for customizing
      characters one by one).
- [x] 2026-12-01 **Darkness's save round trip "changed member 0's record 0x187"** - not the engine: offset 0x187
      (printed in hex) is the carried weight; sweep's `saveload` sets member 0's platinum to 77 by hand without
      working the weight out, and Darkness / Treasures work it out at every load (their originals' Load does -
      play.cpp `character_read`), so the stale 960 saved came back 837 (items 760 + 77 coins - save A, the
      original's own, holds 760 + 200 = 960). The test now recalculates after its edit as it did for Death
      Knights; `saveload` 0 problems in all nine games.
- [x] v0.243.0 **Darkness's saves loaded by the original** (found by the Character Editor's DOSBox check): every
      engine save stopped the original at "Unable to load 1 from 8x8d0" - the .PTY's word after the look (DS 0xA9FA)
      was written 1, the original's own saves 0 (bisected byte by byte in DOSBox). Fixed in load_look; Gateway,
      Treasures, Queen unchanged (their saves loaded).
- [x] v0.244.0 **GOG Secret's save folder** (Tom, 2026-11-29: "Make it work like the other games"): BLADES.CFG
      names C:\SAVE\, which GOG's folder lacks - the engine now makes it (as the original does at its first save)
      and moves the saves beside the game files into it (v0.244.1, Tom: "don't leave the originals where they
      were" - one place to back up or move; v0.244.0's copies cleared too); its saves go there. v0.245.0 (Tom:
      "during the scan"): done by the card scan's play::prepare_game, never at Play's start.
      Checked: playsim save A -> B in SAVE\, the original loads B from SAVE\ untouched (DOSBox).
- [x] v0.232.0 **Gateway's own item / spell code against Curse's** (Tom, 2026-11-29: "Fill that gap", then
      "finish those up"). Compared: every routine of Gateway's GAME.OVR overlays for attacks (0x15FF5),
      spells (0x34AE3, each handler through the dispatch table at 0x3B46C), damage / effects (0x3C033), the
      items screens (0x2D8DB), names and status (0x3EB10) and camp magic / Fix (0x1EC90) against Curse's
      matched ones (tools/devkit/tools/ovrmatch.py --routines --show); the spell checks on Gateway's own table
      (oracles/spells.py gateway): 819 passed, 0 failed. Gateway's own rules now (each with a check that fails
      without it): a flask of oil's blow is fire (0x16281); no spells / items for one standing in a stinking
      cloud or cloudkill as the round starts (0x16035); a spell aimed 3 (Prayer) goes to the caster's whole
      side (0x1850E); Strength d8 for paladins and rangers too, d4 for the rest (0x3798B); Raise Dead and
      poison (0x3946B); Dimension Door out of a stirge's hold (0x399CD); Fear and the death ward 0x85
      (0x39B81); Dispel Magic never takes 0x0D / 0x3A, the engulfed / held fast (0x37FF3); Ready on a scroll
      does nothing (0x2F1C1); its own Fix (0x2158D: "Nothing to fix", the healers' time scaled by lost /
      their healing, + 15 minutes a level of the spells still to be memorized or scribed, + 45 minutes a
      turn to cure the diseased by those who know Cure Disease, a day when no one can heal, up to 4
      rounds). Same as Curse's (checked): Charm Person on one charmed already (the old charm's handler
      gives the side back, then the new - the engine's give does the same); the rest of the screens. Every
      game: a target faces only the first attack(s) of a round (PoolRad two), no turn about - the originals'
      redraw puts the old facing back (Curse 0x14D43 / 0x40C13 and the same in all nine, the Dark Queen
      DQK.EXE 0x26636 / 0x2ACCB; its effect 0xD5's holder always faces east). Facts: the Project's
      claude/rules_round24_facts.md. Left: code 14 (a race-keyed item) and Remove Curse on a slot 11-13
      item - no Gateway item has either.
- [x] v0.211.0 **Character Info on Add Character** (Tom, 2026-11-18): the list's
      empty half shows the highlighted character - name, race, class /
      levels, HP, AC, readied weapon, worn armour, the six scores, the icon
      (the Companion's party card if it fits); like Save Slot Info, an
      Enhancement with its own Settings switch; every game's Add list
      (.GUY files, saved games' members, earlier-game imports, Krynn).
      Look (Tom): the game's own View Character screen's style - its
      labels, colours and layout, fitted into the half.
- [x] v0.207.2 - from the Treasures play-through's first hour (the PortMaster
      session, 2026-11-17; the original in DOSBox beside the engine):
      (1) Gateway characters added in Treasures kept Gateway's item numbers -
      Banded Mail read "Dragon Breath Armor", readied things stayed readied.
      Now the original's routine (GAME.OVR 0x16CC8 / 0x16DEF): each name word
      matched by its spelling against Gateway's words (BORD.DAX block 10),
      the type through the program's table, nothing readied, the effects
      renumbered. Checked: Bron's eleven items and Zoltan's three, names and
      order, the same in both; the one item left behind the same.
      (2) **A character loaded from a save or a character file lost the
      Strength bonus to hit and damage at the first recalculation - Darkness
      and Treasures** (their records have no "uses Strength" byte; it came
      back 0). DOSBox: Durk's THAC0 stays 12 as he readies a shield, the
      engine made it 14. Now the stock saves' own figures come back after a
      ready / unready (Darkness: Guy 4, was 7; Treasures: Maxwell 15, was 17).
      Not checked: monsters and NPCs from the monsters' files (their records
      carry Strength too - giants 18/00); the damage figure in DOSBox.
- [x] v0.234.0: Treasures' transfer says "Cannot use NAME" for each item left behind (GAME.OVR 0x16C65 - the
      name its Gateway words 3, 2, 1, each with a space; twice the game's delay - 0x624:0x10BF), on the menu line
      one after another once the character is added (the original's own place for it not seen; behave treasures
      ONLY=transfer). Treasures, small ones: "Cannot use <item>" is not shown for an item
      left behind at the transfer (not seen: in DOSBox, 2026-11-27, Gateway's BRON, DURK, ELWYN, HALDAR, MARA,
      ZOLTAN came over with no such line - a character with an item Treasures drops is needed).
      [x] v0.221.15: Add Character's list marks the added "* " (DOSBox, Treasures from Gateway: "* BRON" with the
      highlight kept on it) - the mark's GAME.OVR word was missing in Death Knights', Darkness's and Treasures'
      profiles; and every Add list is by name - the earlier game's (and PoolRad's in Curse) came in the folder's
      order (DOSBox lists them by name: BRON DURK ELWYN HALDAR MARA ZOLTAN). Seen by the port's buttons:
      Treasures - Add - Gateway, the list by name, "* BRON" after Add. host tests; behave Curse, PoolRad,
      Darkness, Treasures, Knights.
- [x] v0.205.1 - Gateway played to its end (the PortMaster session, 2026-11-17;
      the original in DOSBox beside the engine, its code read). Ascore's arena
      is a MAZE fight (script word 0x4D01 = 1): the fight doesn't end with the
      enemies dead ("All enemies destroyed. (more)" / "Continue through the" /
      "maze off any map edge."), no "Flee" question at the edge, over as the
      first member leaves, the party then facing the way in word 0x4CF9 -
      the engine ended it at the last enemy and always went north. The view
      stops at the field's edge. Krevish (an NPC from the monsters' file) was
      not drawn in fights. PROGRAM 8 (the ending) showed six empty pages and
      dropped to the party menu - now its picture show (BIGPIC1 0x7E-0x83, its
      24 lines), then the script goes on ("Victory is sweet", Krevish leaves,
      Yartar). Checked: the field, the south way out, the experience (20 a
      member when none leaves, 24 when one of seven does) and all six ending
      pages against DOSBox screenshots.
- [x] (2026-11-27, the PortMaster session: no other game's scripts call it - sweep `combatif` with OPSCAN=38 lists
      every PROGRAM n in each game's ECL files: PROGRAM 8 only in PoolRad, Curse and Gateway, whose endings are
      done; Champions, Knights, Darkness and Treasures never reach it - their endings go by other means, e.g.
      Treasures' PROGRAM 5.) **The other games' PROGRAM 8** (found 2026-11-17): only Curse and
      PoolRad have an ending in the profile (Secret: none needed - it has no PROGRAM 8, 2026-11-20); Champions, Death Knights,
      Darkness, Treasures run Curse's pages with no words (`won = {}`) and
      then stop the script at the party menu. Each game's handler (Gateway's:
      GAME.OVR 0x3FA0, "cmp al,8") says what its PROGRAM 8 does and whether
      the script goes on - read it and watch it in DOSBox (a scratch ECL
      patched to jump to the ending's script: tools/devkit/tools/daxp.py)
      before each game's play-through reaches its end.
- [x] Gateway, small ones left from that end (v0.227.1, below): (a) after the ending's NEWECL to
      Yartar the original's text window is empty, the engine keeps "Victory
      is sweet"; (b) the show's colours - the original's 16 are its own VGA
      shades (the stone greyer), the engine's the EGA ones, as everywhere in
      Gateway; (c) the view's limits at a field's west / east edge are taken
      as the ground's bounding box - only the south edge was seen in DOSBox;
      (d) a charmed last member: the fight ends "won" with nobody on the
      party's side standing (every game's rule? check one in DOSBox). 2026-11-27 (the PortMaster session):
      `combat::finish` now takes a charmed member for no survivor (Lost); and Gateway's end loop
      (GAME.OVR 0x736D) DROPS a member still on the enemies' side (record 0x197 = 1) from the party -
      before or after the charm's effect is taken off? The engine puts every member back (0x197 = 0,
      `fight_cleanup_party`). Not seen in DOSBox. (e) done, v0.221.14: the
      original drops the fallen from the party when a fight is fled, except
      in a maze fight (GAME.OVR 0x7468-0x74E2: a member not running dropped only while the
      maze word, +0x402 = 0x4D01, is 0 - the same offset as 0xCA1E's no-Flee test); the
      engine dropped them in a maze fight too. By the code only (no fled maze fight played).
      v0.227.0: (d) done by the code - the end loop (0x736D) runs after the fight-end effects (0x723E, DS 0x379's
      20 - Charm Person's 0x0B among them, its handler putting the member back) and drops a member still on the
      enemies' side (0x197 = 1): the engine now drops such a member (Gateway only), the charmed come back as
      before. v0.227.1: (a) done - a new block in Gateway starts with the text window empty (NEWECL's handler
      GAME.OVR 0x185B loads the block, "Loading...Please Wait" on row 24 - 0x9800; the playsim's ending, ECL6
      block 28 from 0x8DB5: PROGRAM 8, "VICTORY IS SWEET ...", NEWECL 1 - Yartar's screen with the window empty, as
      the PortMaster session saw in DOSBox). (b) kept: the engine runs Gateway in its EGA mode everywhere (DOSBox
      EGA = the engine's pictures exactly, gateway_facts 3); the ending's show in EGA is the original's EGA show -
      VGA colours would be a Gateway-wide change, not the show's. (c) kept as it is: the view's limits are the
      field's ground on both axes alike (the builder leaves out every square off the map, west / east as
      south); the south edge matched DOSBox, west / east by that symmetry only - not seen.
- [x] Gateway, from the PortMaster session's play-through (2026-11-16, DOSBox
      beside the engine at Ascore's arena, v0.203.11): (1) done, v0.205.1:
      no "Flee" question in a maze fight only (GAME.OVR 0xCA1E). (2) done,
      v0.205.1. (3) moved to Treasures' list below. (4) v0.227.0: not the
      engine - the playsim's training test chose the list's first LINE, a
      level's heading (id 0), so nothing was learned; with the list's own
      highlight a magic-user learns a spell a level and the list holds 2nd /
      3rd level ones as the slots come (TTHREE 2 -> 6: Burning Hands, Charm
      Person, Reduce, Friends learned; "can memorize 4 2 2"); the engine now
      ignores Learn on a heading. (5) v0.227.0: a new block (a town entered
      from the wilderness) ends Gateway's move mode - by the play-through's
      DOSBox report, not seen again here.
- [x] v0.234.0 Treasures (from Gateway's list): `field_ends_at_map` and `party_left` - by the code. Treasures'
      flee routine (GAME.OVR 0x27449, Gateway's 0x16E7F) sets no way-out word and has no maze: `party_left` stays
      Gateway's. The indoor field: Gateway's side code (0xF18B) and Treasures' (0xC64C) are Curse's - walls round
      the map but in the centre's row; there was no "field ends at the map". What the 2026-11-16 DOSBox check saw at
      Ascore's arena is Gateway's MAZE fight: its field is centred on the square the arena's script sets before each
      fight (words 0x4CFE / 0x4D00 - 4,13 for the first; GAME.OVR 0x10C35) and the party stands at its own square
      from there (0x107EB: party - centre; the foes `dist` on from it) - so the party starts on the field's last rows
      and walks off its edge. `field_ends_at_map` and its view limits are gone; `combat::place` takes the party's
      offset. Treasures' centre is always the party's square (0xFFDB). Checked: the playsim at the arena (block 27,
      MOVE AHEAD): "maze field centred at 4,13 (the party -1,+2)", the party on rows 23-24 with floor under them and
      the field's edge below; behave, all nine games.
- [x] PoolRad play-through to the end (Tom, 2026-11-16; the Project's
      claude/playthrough_poolrad.md): a new party, the clerk's chain to
      "CONGRATULATIONS! YOUR QUEST IS OVER!" - no engine bug found. Big
      fights by Quick were skipped by flags (trolls, Mace, kobold throne,
      Zhentil dwarf wave, Stojanow towers, the hall guards); three places
      reached by the playsim's TELE / AREA jumps (pyramid north wing and
      exit, Valjevo inner castle's upstairs). Open:
  - [x] (2026-11-27: the original's own - its IF tests the AND's result the other way round, coab's AndOr
        sets the compare flags as the engine; kept, SPEC 12 not needed) DOSBox: Valjevo laundry "USE THE CLOTHING AS A DISGUISE?" - YES
        sets the disguise but prints "WELL THEN, GOOD LUCK", NO prints
        "THEY HELP YOU PUT ON THE CLOTHES" (ECL5 6 0x84DA / 0x8096: the
        script's AND then IF) - is the original's text the same way round?
  - [x] Side quests not played: the lizardmen keep, Bivant (Buccaneers),
        the silver dragon, Valjevo's NE / NW quadrants. [2026-11-27, v0.222.0: function-checked by sweep's `events`
        on PoolRad - every script block of ECL1-8 entered, every square stepped on from every side (256 steps a
        block, the GOG save A party, the party can't fall): no hang, no script fault; its two "out of time" fights
        (ECL6 1, 2 against 56; ECL8 16, the lizardmen keep, 5 against 24) were the test's own - the party that can't
        fall against two dozen lizard men past round 100 (TURNLOG: every turn taken, the lizard men hitting).
        The six fights the play-through skipped by VMSET were lost by the party's Quick, not stuck.]
- [x] v0.200.5 (Tom, 2026-11-14: "If you run into trouble with a savegame
      ... create a party quickly and save them"; the rest of the party
      menus beside the originals in DOSBox, a character made and added in
      each):
      - **Secret asks "Pick Character" "Select Exit"** for Drop (seen; its
        Modify / View / Remove taken to be the same routine's, as
        Gateway's) - the engine acted on the selected member. `party.pick`
        set (GAME.OVR 0x2B1ED / 0x2B1FD).
      - **Secret's creation questions start on Yes** - "Reroll stats?",
        "Is this icon ok?", "Save NAME?" (GOG's 1.30; the engine had No,
        from an earlier note).
      - Gateway: the same as the engine - the saved character isn't added
        by itself; Add goes straight to "Add a character: Add Exit"; back
        at the menu the highlight is on Drop Character; "Pick Character
        Select Exit"; Reroll on No, the icon and Save questions on Yes.
      - **Curse and PoolRad run too** (Tom, 2026-11-14: GOG's copies take
        any answer at the code wheel; PoolRad needs GOG's layout - its
        folder's parent as C:, `cd POOLRAD`): the same as the engine.
        View and Modify act on the selected member at once (Curse "Trade
        Drop Heal Cure Exit", "Modify: Keep Exit"; PoolRad "View: Trade
        Drop Exit", "Modify Character: Keep Exit"), Drop asks "Drop NAME
        forever? Yes No" on No, no "Pick Character"; PoolRad's new
        character is saved without a Save question and not added; Add
        goes straight to "Add a character: Add Exit". Esc does nothing at
        their Yes / No.
- [x] v0.200.4 (Tom, 2026-11-14: "check the DOSbox versions ... make sure
      we're following what the actual games do"; the originals run side by
      side with the engine on the party menu, GOG copies):
      - **Esc at "Pick Character"** goes back to the party menu in the
        originals (Death Knights, Darkness: no Exit word; Champions,
        Treasures: Exit does the same) - `play::back` does it now (the
        PortMaster port's B). Esc at a Yes / No does nothing in the
        originals; Back answering No there stays ours.
      - **Darkness and Treasures ask "Pick Character" for Drop, Modify,
        View and Remove** (Darkness "Select", Treasures "Select Exit") -
        the engine asked only for Darkness's Drop and went straight on for
        the rest (Remove took the selected member at once). `party.pick`
        / `pick_menu` set for both; Drop no longer asks twice
        (`was_picked`).
      - **The Dark Queen's Delete Character** is not a party member's
        drop: it lists the saved characters that aren't in the party under
        "delete a character: " with "Delete Exit"; Delete asks "Delete
        NAME forever? ", then "Are you sure? "; Esc at the question: the
        list again; nobody saved: "No characters to delete." (`q_deleting`,
        `q_find_deletable`, profile `del_*`). Its Remove Character takes
        the selected member at once, as the engine did.
      - Checked and the same as the engine: Champions' and Death Knights'
        party menus (lines, the highlight on Modify after a load, "Load
        from where?" only in Death Knights, Champions' "Pick Character
        Select Exit"), Death Knights' Drop ("DROP NAME FOREVER" on No).
      - **Not rechecked**: PoolRad, Curse, Secret (Secret's Load did
        nothing in this DOSBox copy - its save path) and Gateway (no saved
        game ships). The engine leaves out "Initialize Mouse/Joystick" in
        every game (nothing to initialize).
- [x] `play::walking()` was false on the marker overland maps (Champions,
      Death Knights, Darkness) even after Move was picked, so a front end
      whose direction keys follow it - the PortMaster port's D-pad - could
      not cross them (found by the port's button test, 2026-11-14; the
      boards' movement keys call `play::act` whatever it says). True now
      while Move mode is on there - v0.200.1. On 320x240 the key row turns
      to the movement arrows after Move, as in the 3D areas.
- [x] v0.200.2 (Tom on a handheld, 2026-11-14): **Death Knights' fight
      field** - its open squares were black and only the trees / rocks
      grey. Death Knights has no RANDCOM.DAX: its WILDCOM block has 38
      frames, the last four the ones RANDCOM holds in the other games (the
      open ground's dotted tile among them); they are read now, and a
      square whose picture isn't there is the field's empty colour.
      Checked against the original in DOSBox (save A's first fight).
      Indoors (DUNGCOM, 25 frames, no RANDCOM): pictures 34-39 - tables,
      chairs, a body - still have no source; squares that ask for them are
      plain floor. To check in DOSBox when a Death Knights indoor fight
      with furniture is at hand.
- [x] v0.200.2 (Tom): **the Dark Queen's Delete Character** - "Pick
      Character / Select" took no cursor keys (the Dark Queen was left out
      of the pick's nav / nav_point: Select acted on the party menu's
      button behind it, Up / Down left the prompt). Up / Down pick the
      member, Select asks now, as Darkness's Drop. Its question was the
      name alone: the Dark Queen's own words added to its profile ("drop "
      " forever " "Are you sure? " " is dumped out back." " bids you
      farewell." " breathe a sigh of relief."). **Not checked against the
      original**: DQK.EXE also has "Delete %s forever? " and "delete a
      character: " / "Delete Exit" / "No characters to delete." - the
      original's Delete Character may list the saved characters' file
      rather than the party; a DOSBox look is owed.
- [x] Journal scan misses (Tom, 2026-11-14, from the PortMaster port: the
      Steam Treasures' Introduction "doesn't exist"; every game's journal
      checked in both releases with the port's `tools/jlist`): v0.198.1 -
      (1) a PDF whose last cross-reference stream lists more than 8 /Index
      pairs was refused whole - the Steam Champions / Death Knights / Dark
      Queen journals and GOG's Dark Queen (27 - 38 pairs): no book, no
      sections; (2) their OCR text layer names every glyph ".null" and
      lists only some in /ToUnicode - the rest now keep the base
      encoding's letter (digits 2 - 8 were lost: "Tavern Tale" without its
      number); (3) headings with a scan's ornaments: "~i INTRODUCTION ~",
      "U Tavern Tale 12"; (4) the Introduction under a centred heading,
      its first paragraph in larger letters, columns that end short of
      the page's foot, a line in pieces, specks. Now: Steam Champions 88
      entries + 57 tales (as GOG's table), Treasures' and Gateway's
      Introductions whole, Dark Queen's entries from GOG's PDF text.
- [x] The Dark Queen's Introduction ("A letter from the general"): its OCR
      text layer is unreadable, but the game never refers to it (2026-11-15:
      no "introduction" in its scripts - ECL.GLB unpacked with
      hlib_unpack.cpp, strings by ecl_strings.cpp - nor in DQK.EXE), so it
      doesn't matter; the book's page picture shows it. Tom confirmed
      (2026-11-14): no entry 13 in Darkness, Death Knights or the Dark Queen,
      GOG or Steam.
- [x] Journals' text (v0.200.5, 2026-11-15; jbook.cpp on 11 journals with
      a text layer - Steam Curse, Darkness, Gateway, PoolRad, Secret,
      Champions, Death Knights, Dark Queen and GOG's Champions, Death
      Knights, Dark Queen): every entry found but 13 in Darkness, Death
      Knights and the Dark Queen (their pages go 12 -> 14; the Companion's
      Game.dat has none for Darkness / Knights and "-" for the Queen) -
      confirmed by Tom: those books have no 13. Fixed: Champions' check boxes read as
      letters before the heading ("L7 Journal Entry 1", ",J ...", "U
      journal ...", "JJournal ...", ".JJournal ..." - 18 entries were lost
      into the one before, now all 88); Death Knights' map entry 44 (its
      title on the heading's line, and a speck above it); the Dark
      Queen's 26 (OCR'd "20": a number seen before, right after 25, is
      taken as 26); Darkness's and Gateway's Introductions end where
      their next chapter starts (they ran on into the rules).
      Steam Treasures (Tom split it in two, 2026-11-14): its scan reads
      "JOVRNAL ENTRY" for 17, 20, 21, 23 - taken now; all 83 and its whole
      Introduction (unchanged by the Introduction-end rules).
- [x] Curse's "INTRODUCTION - or -" (v0.200.3): only a title over
      Journal Entry 1 in the book, so no Introduction section; the Steam
      Gateway journal's Introduction was its contents page (the contents
      line "Introduction: First Night in Yartar ..... 1" taken as the
      heading) - a contents line is no heading now; checked with
      tools/devkit/tools/jbook.cpp on the Steam Curse, Darkness, Gateway,
      PoolRad, Secret and GOG Dark Queen journals (only those two change).
- [x] The Dark Queen's ending pictures (PROGRAM 1, block 60): v0.200.0 -
      FINAL.TLB's three animations over the screen with song 8, as
      DQK.EXE's 0x3878B (its steps from qfinal.py; DOSBox: the same frame
      each second, ~31 s).
- [x] Companion Party view (Tom, 2026-11-14): a class with the experience
      for its next level in yellow, name and level (F2/M1/T2: only M1),
      long and short forms - v0.200.0 (checked: Curse, PoolRad, Darkness,
      Gateway, Queen saves with experience set - playsim SETEXP).
- [x] Music finished (v0.199.0): the Dark Queen's 8 AdLib songs (Miles'
      AIL 2 driver run through its API - music::render_ail; Unicorn equal
      on all 8, DOSBox equal on the title, 1828 notes) and Champions'
      title tune (Electronic Arts' driver, MIDI.DAX 3 - music::render_ea;
      Unicorn and DOSBox equal); Knights' effects stop its music
      (START 0x5DC0, confirmed). The MicroMagic songs don't loop (none
      wrote within 8 s of their end). For the PortMaster port: play.cpp
      needs music_make.h's inline songs() / path() / have() (now with the
      game's profile), platform/audio.h's audio_wide() / audio_play16()
      (weak stand-ins in play.cpp: 8-bit when absent) and play::set_music;
      the scan's music_make.cpp (make / ready) renders the files.
- [x] v0.271.8 Curse's travel map names stayed over a fight on the road (Tom, 2026-12-07, the Android app: "city
      names on my battlefield"): `play::map_labels` gives none on any screen but the game's own (a fight, its
      treasure, the camp, View ... draw over the map while its picture is still the one loaded). Check: `behave
      features` ONLY=mapnames (K14: 14 names on the map, none on nine other screens - the states set by the check,
      not a road fight played).
- [x] v0.271.3 The Gold Box Companion's combat icons (Tom, 2026-12-07: "find them and include them in our icon
      customization routines" - in since v0.74.0 for /GOLDBOX/GBC): also found in a game's own GBC folder
      (`gbc_icon_dir`), kept by Clean Up Game Files. Checked: the playsim's gallery with the icons only inside
      Curse's folder ("2 of 6" pages, 3 without); the port by its buttons, both layouts.
- [x] v0.271.4 Tom, 2026-12-07: the Companion's folder beside the games found by its name's start - GBC* ("GBC
      v2.65": "Use a wildcard in your search, such as GBC*") - `game_find::gbc_name` / `gbc_top`; the icon gallery's
      icons (`gbc_icon_dir`), the passed-over folders and Clean Up's guard use it.
- [x] v0.271.6 Tom, 2026-12-07 ("have cleanup keep those three categories ... We may use them later"): Clean Up Game
      Files keeps a game's own Companion's per-game pictures and lists (GBC/Games/<game>/*.bmp, *.txt - the named
      characters' icons, Head / Body / World / fonts, Icons / Levels / XP / Effects) beside Game.dat and the JE pictures.
- [x] v0.274.0 (Tom, 2026-12-08 17:37: "Continue" - the map pieces): **found by the game's own squares** (each
      square's event byte, the walls, a step onto it with the playsim), the book's drawing only the guide:
      * Champions' Shadowpeople's Tunnel (GEO3:81 rows 10 - 15, drawn from the game's walls): 14 the stair 15,15;
        15 the room 13-14,12-14; 16 the 2 x 2 room 7-8,11-12 (its door onto row 13, as the book's); 17 the room
        2-4,10-11; 18 the door 0,10. The book unrolls the tunnel and is a row short beside 15 - no book piece fits.
      * Champions' Duerghast 2nd Floor: the game has it TURNED a quarter (0-4,12-15); the book's bottom row is the
        game's column 0 - the stairs 0,12 / 0,15 and the death knight's squares 0,13 / 0,14: the three 17s there
        (Tom's guess, row 15, replaced - told).
      * Death Knights' Vingaard Keep: the inn is the book's north-west block - the game's 12-15,0-2 wrapped round
        the map's edge, half a row up, on the grid of the strip under it (row 292's): its piece in, 7 at 12,0 and 6
        at 14,2 (Tom's squares).
      * Pools' Manshoon's Tower: the upper levels' inner rooms are the game's 11-15,0-11 (the ring is the ground
        level's): Second Level rows 0 - 5 (12: 11-12,0-2; 11: 14-15,2 / 11,3 / 12,5; 13: 13-14,3-4), Third Level
        rows 6 - 11 (16: 13,7 - its fight; 14: 13,9; 15: 11,9 / 15,9 - the ambush's fights). Column 11 and row 11
        were under the ground piece's blank paper - now the game's walls.
      **Not placed, say so**: Manshoon's 17 (Gelt's gaze - no event square; rows 10 - 11 somewhere) and the Top
      Level's 18 - 20 (no 4-wide part of the game's map found for it); the Flying Citadel's tower levels (done v0.281.0); (Secret's mines' markers done v0.275.5; the Ruins' done
      v0.275.4); the Dark Queen (Tom's matrix). 5,454 rows.
      The sweep's events mode with BLOCK alone takes the monsters from the boot save's area (Champions' Duerghast
      showed "MON2CHA #16: no monster" - the tool's start, not the game: the files are by (area + 1) / 2).
- [x] v0.273.2 (Tom, 2026-12-08 17:37: "You should be able to add magical plusses to arrows in the items tab, but you
      can't. The magical enhancement buttons are missing") the Character Editor's magic bonus on **arrows and
      quarrels** - `ed_bonus_ok` took weapons, shields and armour by their slot; arrows / quarrels are the quiver's.
      A pile's name never takes its plural s on the bonus's word ("12 Blessed Quarrels +2" - it read "Quarrel +2s";
      items::Names::name, a case no item of the games' own has: Curse's 96 magic catalogue names the same before
      and after). playsim EDITPLUS (Curse: Arrows +1 -> +2 -> +3 -> +2, Quarrels, Darts, Blessed Quarrels; Secret,
      whose names are stored: Arrows). Not tried: Pools / Champions (the test's save step didn't reach the editor).
- [x] v0.273.0 (Tom, 2026-12-08 15:56: "wrap up those outstanding items") **every book's keys checked** -
      tools/cluebook/keycheck.py sets each keys_<game>.json against its book's text (an entry's box holding another
      entry's start, text no box covers, a box with no words, numbers skipped; and a list of maps with no key and
      keys with no map) and the pages it named were looked at (keyview pictures). Found and put right:
      **Secret** - the ten mine levels' keys and their lettered Common Events were read but joined to no map (the
      mines came into the table after the keys): joined, Level 6's 64 - 66 back from Level 7's heading; the Ruins of
      Old Verdigris joined; **the Western (23) and Eastern (16) Crevasses' keys read** ("N [x,y] ..." entries -
      never read); the Well of Knowledge's 21 / 22 and the Frost Giant Village's 28 - 31 back from the next
      headings; four boxes with no words dropped. 435 entries (285). **Champions** - Gargath Keep (18) and Kernen
      Base (14) never read: read by tools/cluebook/keys_champions.py (this book's entries start indented beside a
      red number the text layer often loses); Kernen Square / Base each on its own squares of the one map; Sanction's
      "21-23". 484 entries (428). **Pools** - the Tower of Marcus's Upper Tower (levels 9 - 11) has a key of its own,
      1 - 20, that had been swallowed whole by the lower tower's entry 22: its own section on map 67 (the lower
      tower's on 70 / 71); the Ruined City's key read; the Small Keep's joined. **Pool of Radiance** - Sorcerer's
      Island and Valjevo's Inner Tower number each level from 1: each level its own key on its own squares (Level
      3's and the Lower Level's entries had been run into Level 1's). **Treasures** - Ice Peak's 17 (read "11").
      Gateway, Death Knights, the Dark Queen: nothing found (Gateway's flags are paragraphs inside entries).
      Shared reader: tools/cluebook/keyread.py (keys_curse.py uses it - Curse's file comes out byte for byte the
      same). kColsGogSecret renumbered again (checked: every map's column the same as before).
      **Markers**: the numbers the new keys let through, read again in a second work folder and taken for those
      maps only - Secret's Well 21 / 22 and Village 28 - 31, Pools' Small Keep and Ruined City, Champions' Gargath
      Keep (10 of 18; 6 by eye), Kernen 11 / 13 / 14, Sanction 22 / 23, Ice Peak 17: 5,416 rows. The readings
      table.py is made from are in the repo now (markers/found/*.json - positions and numbers only), so the table
      can be made again without the scratch folder.
      **The map pieces: see v0.274.0** (then: not done; each needs the game's scripts, not the book alone):
      * Champions' Shadowpeople's Tunnel (Huerzyd's 14 - 18): the book draws it unrolled (three long corridors
        joined by arrows); the game has it in GEO3:81's rows 10 - 15 - corridors along rows 13 / 14 / 15 whose west
        ends (0,13 / 0,14 / 0,15 - events 0x97 / 0x95 / 0x93) carry the party on, rooms at 2-4,10-11 (0x9B),
        7-8,11-12 (0x99), 13-14,12-14 (0x92), single squares 0x98 8,10; 0x9A 6,12; 0x96 11,12; 0x94 10,14;
        0x91 15,15; 0x9C 0,10 (playsim sweep, EVMAP=1 BLOCK=81). Which is 14 .. 18: the sweep's walk showed no words
        there (they hang on the story's flags) - to do: the script's blocks read, or a walk with the amulet set.
      * Champions' Duerghast 2nd Floor: the game's 0-4,12-15 (a 4 x 2 room in a ring); Tom's guess for the 17s is in.
      * Pools' Manshoon's Tower levels 2 - 4 (11 - 20): the game has ONE outer frame (0,0 - 12,11) and other rooms in
        12-15,0-10 the table leaves blank - probably the upper levels' inner rooms, the ring shared; not proved.
      * Death Knights' Vingaard Keep 6 / 7 (the inn, the book's north-west block): rows 0 - 1 of the game's map are
        in no piece of the table.
      * Champions' Flying Citadel tower levels: a marker needs the level the party is on (three shared boxes).
      Markers still unplaced on maps that have pictures (classify's lists, second work folder): Secret's mines
      (done v0.275.5 - their rings found by shape); the Ruins done v0.275.4.
- [x] v0.272.0 (Tom, 2026-12-08 14:58, from his own books: several "missing" markers were **the key reader's faults** -
      "Note where the headings are in the text. That's where each map's marker text starts"):
      **Curse's keys made anew** (tools/cluebook/keys_curse.py: each section by where it starts and ends in reading
      order, an entry at the next number; every key page looked over on keyview pictures) - the first reading had
      lost whole columns (Dracolich 6 - 11, the Thieves' Guild's 2 / 3, the Wizard's Tower's 3 - 5), run entries
      together (Fire Knives 12 - 15 inside 11; the Grand Ruined Temple's 13, 17, 18) and made entries of stray
      numbers (the Temple's "19" / "23", the Caverns' "13" / "14"); Oxam's Tower's Levels 3 - 7 keyed now. 249 key
      boxes, 313 entries read (285 before); GOG's book the same. **Patched by eye** in the other books where the
      numbering jumped: Gateway's Kraken 19 / 20 (a line starting "20-30 minutes" taken for an entry "20-30"),
      Ascore's 19 - 26 moved off it (the next page's Final Combat - no map of ours); Secret's 45 / 46 to Levels 6 - 3
      (Level 3's, the page before), its Dreadlord's 7; Champions' Jelek 1, Neraka City 7 / 8 / 9, Huerzyd 15 / 16 /
      17, Kernen 11, Duerghast 5's stray boxes; Pools' Phlan 13, Kalistes' Temple 3 / 4. An entry starts with a
      capital (the scans' bold F / S read small). kColsGogSecret renumbered (a section fewer).
      **Markers**: Tom's squares in (Wizard's Tower 8; Moander 1 / 4 and Level 2's 1; Secret's Level 7 24, Level 3's
      45; Gargath 1 on the gate's square under 16; Duerghast's three 17s by his guess - 0..3,15; Neraka Prison's
      second "22" is 23), the numbers the corrected keys let through (Curse +40-odd), and **a number printed on the
      line between squares is on every square it touches** (Tom: "in the intersection of a 2x2 square room,
      highlight all four" - table.py, within a fifth of a square of the line): 5,319 rows.
      **Not done / open** - the Curse rebuild was page by page; **Champions (its red numbers are often lost by the
      text layer), Pools, Secret, Gateway were patched only where the numbering showed a gap - not looked over page
      by page; PoolRad, Treasures, Knights, the Dark Queen not looked at again.** Markers that need a map piece we
      don't draw yet: Huerzyd's 14 - 18 (the Shadow People's Tunnel, under the temple on its page), Duerghast's 2nd
      Floor (the 17s are in, on blank squares), Manshoon's Tower's levels 2 - 4 (11 - 20). Champions' Flying Citadel
      tower levels (P's 4 - 6, 8 - 12, 14 - 19): all played in the game's three shared boxes - a marker there needs
      the level. Vingaard Keep's 6 / 7 (the inn, the book's north-west corner): not found in our 16 x 16 picture.
      Secret's Temple of Tyr 1 is on the page's upper map (the town outside), Curse's Dungeon 9 (Entrance to
      Caverns) falls on the Caverns' own squares, Champions' Ogre Base 5 is not on the book's map (Tom: leave it).
      The Dark Queen: Tom is making its matrix himself. Hand-added numbers light one square (the reading's own
      carry their place and light all they touch).
- [x] v0.271.10 (Tom, 2026-12-08: "Continue") the marker table looked over by eye: every flagged map of the eight DAX
      games and three of the Dark Queen's - 262 numbers added, 5 taken out (tools/cluebook/markers/overrides.json,
      rev.py / ovr.py); 3,760 markers. Left: the Dark Queen's other maps, the 104 unflagged maps unchecked, the
      walkthrough comparison.
- [ ] v0.271.9 **The marker table** (Tom, 2026-12-07 18:07: "view the maps at the highest resolution you can ...
      also sharpen ... compare the results against gamebanshee and other walkthroughs"): `cluebook::markers`
      (cluebook_markers.cpp, 3,503 markers on 183 maps; tools/cluebook/markers/ - its README says how each number is
      read and what was checked). Precision first: a number is kept only where its map's key has it and nothing
      crowds it. **Open**: about one key number in nine found on no map (faint print, digits run together, the Dark
      Queen's "15A" kind) - the flagged maps to be looked over and filled in by hand; GameBanshee / walkthrough
      maps set beside ours, their extra marks - **dropped** (Tom, 2026-12-11: "no, let's leave them alone":
      nothing from GameBanshee or walkthroughs in the table); markers on the maps laid out as the book draws them
      are in the book's squares.
- [x] v0.271.7 Tom, 2026-12-07 (the Android app's Map Markers view: a book with no words shown as its page, "start the
      zoom at 1 column width at the beginning of where it starts the marker descriptions ... for known cluebooks, you
      should be able to create a matrix"): `cluebook::key_col` - for GOG Secret's and GOG Gateway's books, each key
      section's column (left, right) and first entry's top on its page, in thousandths; `tools/cluebook/keycols.py`
      carries the Steam edition's key boxes onto the other scan (SIFT, a homography; every page 140+ inliers but
      Gateway's sections 5 and 17 - 37 and 99, looked at: right). Positions only.
- [x] v0.271.5 Tom, 2026-12-07 ("the scan should choose the best resource depending on what is available, including
  all resources available"): journal::make takes a Companion's Game.dat too - a scanned (GOG) journal's entries that
  Game.dat has as plain text are that text, the scan's pages left for the maps without a Companion picture, the long
  entry and the tales (`journal::subs` the count); fix_key knows the Companion's own download (gbc.zorbus.net) as the
  same nine journals.
- [x] v0.271.2 Tom, 2026-12-06: Curse's travel map's names missing in play (the app) - they followed the party
      square's picture-0x50 rule; now shown whenever the map is uncovered (`pic_over_map`). Seen on the PC port: the
      northern map (ECL1 block 81) named.
- [x] v0.268.0 Tom, 2026-12-05: Curse's travel map names its places (`play::map_labels`; SPEC "Curse's travel
      map: the places named") - the front ends draw every name at its mark. Tom asked whether the party's square
      blinks: the original's code does (coab's MapCursor, ovr027's wait loop) and the engine's as it.
- [x] v0.271.1 PoolRad's half-elf **Cleric/Ranger** (Tom, 2026-12-06: "You forgot the Cleric/Ranger class combo for
      Half-Elves"): offered after the Cleric/Fighter with Paladins & Rangers on; good alignments; the ranger's
      training mask the fighter's alone (the program's would have trained the ranger with the cleric). Checked:
      `behave pool` ONLY=palrang (177); by the game's menus - created, trained in the hall, a fight.
- [x] v0.271.0 **Paladins & Rangers in PoolRad** (Tom, 2026-12-06: an Enhancement, a toggle, off by default, a
      message about the saves when it is turned on): SPEC 11 `CYD_POOL_CLASSES`. Checked: `behave pool` ONLY=palrang
      (162 checks against the Player's Handbook pp.22-25 and Curse's tables; the whole PoolRad suite 591 with the
      switch off); in the playsim by the game's own menus - a paladin, a human and a half-elf ranger created, added,
      trained to 8th in the game's hall, View's Heal / Cure, a fourth ranger and evil-with-a-paladin refused, a fight,
      saved and loaded, brought into Curse by Add Character; fightfuzz / monkey under the sanitizers with them in
      the party.
- [x] v0.270.0 GOG's Linux and Mac releases (Tom, 2026-12-06: a Linux player's art not found): their game folders,
      icons (support/icon.png, app.icns) and PDFs found, Clean Up keeps the icons (SPEC "GOG's Linux and Mac").
- [ ] PortMaster / Android: the port's own icon and PDF search (art.cpp find_icon, jour.cpp documents) wants the same
      places - support/icon.png, <Game>.app/Contents/Resources/app.icns and Contents/Resources/game/ (its session,
      with the pin past 0.270.0).
- [x] v0.269.0 Spell Areas (Tom, 2026-12-06): the squares an area / cloud / cone / bolt spell takes shown while
      aiming, Sleep's chances framed (SPEC 11 CYD_AREA_PREVIEW); Cloud Placement - a 2 x 2 cloud spreads away from
      its caster (CYD_CLOUD_NEAR, an Enhancement).
- [ ] PortMaster / Android: `play::Options::area_preview` (Spell Areas) and `cloud_near` (Cloud Placement), both on
      by default, want their Enhancements lines there when the pin moves past 0.269.0 (their sessions).
- [x] v0.267.0 Tom, 2026-12-05: a big monster's lower square couldn't be aimed at (the aim jumped to its head,
      out of a Fireball's reach), and area spells' targets went in the fighters' order - now the aimed square is
      the target / centre and an area goes in Tom's spiral (SPEC "An area's order and aim"). Sweeps: the original
      recorded in DOSBox (PoolRad, kobold caves): speed 5 - SWEEPS, attack pose, hit, skull with "goes down",
      field back, the next blow, as the engine; speed 0 - the original's messages and skulls also pass in a few
      frames (a 20-kobold fight over in ~25 s). Tom (22:38): wrong - the engine's sweep is not the original's. v0.268.1:
      the swing back to the original's 100 ms, every page's sound heard out before the next (a kill at speed 0 now
      ~1.9 s: swing, hit, fall + skull + death sound, then the next swing), "sweeps" before the first swing. Why the
      checks missed it: the playsim ran a fight in 50 ms steps with no sound playing, so nothing could cut off; it
      now has REALTIME=1 (the board's clock in 2 ms steps with FTICK=2, the sound output fed as it goes) and FSPEED.
      And DOSBox here ran at 20,000 cycles - GOG's games run at 3,000 (cycles=auto, real mode).
- [x] Sweeps' order (Tom, 2026-11-10, 5.0", PoolRad, Podol Plaza goblins:
      one swing, the first skull, then all the swept goblins gone at once,
      no more sounds or rolls). Not reproduced: Tom's own party (his save
      G, speed 1) in the playsim's fights (12 sweeps) and in the REAL 5.0"
      firmware in QEMU (runat 85F9 + "runat FFFF" = all Quick; the
      emulator build logs each page / event with its time) - every blow
      its own attack pause, roll, hit page, fall + skull, field put back,
      then the next. Asked Tom for his firmware version and how he
      attacks (Aim / Target, a step into the goblin, Quick).
      Tom (19:00): his Speed is 0, he attacks by Move + a step into the
      foe (and on Quick). At speed 0 the pages wait 0 ms and our attack
      pose 10 ms (SPEC 12: the originals' Delay(100) is fixed) - a 3-goblin
      sweep is over in ~0.3 s. Open, asked Tom: (a) the originals' fixed
      100 ms attack pause back; (b) "a tap moves on" in fight pages is the
      engine's (v0.32), not checked against the originals - check / follow;
      (c) capacitive taps are queued (cap::sampler) - several taps act on
      several pages in a row.
      (b) decided (Tom, 19:05): "a tap on the combat area should end Quick
      for all characters. It shouldn't be skipping game events or display
      events" - v0.195.1: a fight tap skips nothing, takes the party off
      Quick (SPEC 12 "A tap in a fight"); checked by fightfuzz FUZZTAPQ
      (R14, nine games, and R14 fails with the hand-off taken out). (c) is
      now moot for pages (a tap no longer moves them on). (a) decided (Tom,
      20:05): no - the attack pause stays ours (10 ms + 10 a speed step).
- [x] Status lifecycle round (Tom, 2026-11-11: "statuses ... enabled
      when they should be ... disabled when they should be ... don't last
      or hang too long or not long enough"; no firmware change needed):
      fightfuzz R17 - every effect against the game clock's minutes (a
      minute a round; time 0 for ever; at or under the step it ends; the
      Dark Queen's clock at the round's start): too long / a wrong count /
      gone in a minute nobody acted; R18 - the fight's end takes exactly
      the game's own list (+ charm / dragon fear with Game Fixes) and keeps
      the rest; monkey P8 (P8FX=1 puts timed effects on) - out of fights
      the same clock rule. Results, nine games x two seeds: thousands of
      countdowns and run-outs, 0 broken. Also found: party_check never kept
      `s.hp`, so P1's wrap, P3 and P4 (checks against the last look) never
      ran - fixed, they pass.
- [x] Companion: Charmed after the fight / Dirten Drained (Tom,
      2026-11-11, PoolRad, Valhingen's vampire; his save F): v0.196.4 -
      the charm's effect ends with the fight under Game Fixes (PoolRad's
      own end keeps it; a loaded save's goes too); Dirten was never
      drained - his NPC record (MON1CHA / MON3CHA 107) has 0xFF in the lost
      levels / HP, counted down by his training and Restorations to 250:
      Drained counts 1-127 only, and with Game Fixes 0x80+ is none for
      Restoration, training and drains (SPEC 12). Checked on his save in
      the playsim (Party view: all OK), R16 / R16NEG, host test.
- [x] Drained in the Companion's party view (Tom, 2026-11-10, v0.196.0):
      red, also for characters drained before (their saved lost levels).
      Checked: fightfuzz FUZZDRAIN=1 (every monster drains) fight_check R15
      - each drain shows at once (PoolRad 39, Darkness 41, Treasures 178,
      Knights 144, Queen 111; 0 missed), host test test_drained (saved
      PoolRad / Curse / Darkness records), a playsim snapshot (PoolRad save
      with one member's lost-levels byte set: "Drained" in red).
      Curse, Secret, Gateway and Champions have no fight-time level drain
      in the engine - as their originals: their programs have no drain
      words at all (GAME.OVR / EXEs; PoolRad "is drained", Darkness /
      Treasures / Knights "gets drained" - the games the engine drains in).
      Their Restoration still serves imported drained characters.
- [x] Treasures K8 (fightfuzz FXCHECK, seed 5 fight 1): with Show Rolls
      on, a blow that met a mirror image sent the attack back to the
      original's pages, and a miss beside it lost its roll - v0.195.2: one
      page a blow there too (Secret / Gateway / Treasures fuzz clean).
- [x] Flash check (2026-11-10, all games, seeds 3 and 7: 0): the rest's
      clock row no longer counted; the Dark Queen's box frame cells at a
      row's ends no longer make a cleared row "shown" (its one report was
      that). v0.195.2: an encounter rolled on a rest step that had its own
      message ("has memorized ...") is told after that message's wait, not
      over it (same dice; stopping the rest then still lets it break in).
- [x] Messages too quick to read (Tom, 2026-11-10, PoolRad's training
      "Not Enough Experience"; v0.194.0): Readable Messages (CYD_READ_TIME,
      Settings key, on) - the menu line's notes, camp spell lines, the
      rest's words, a script's pause after its text, PoolRad's treasure
      lines stay at least 1 s or until a tap. sweep flashcheck (devkit
      flashcheck.sh): originals' timing 88 finds over 2 seeds x 9 games,
      with the comfort 0 over 3 seeds x 9 games. Fights keep the Speed
      setting. Not reached by the monkey: every script's own pauses.
- [x] Fights and Readable Messages (Tom, 2026-11-10): fights' pace is the
      Speed option's - Readable Messages stays out of fights.
- [x] 5.0" Enhanced Map/Party Display Strip (Tom, 2026-11-10; v0.192.0): Settings switch
      (on by default), the game against the left edge, the strip 1:1 -
      Party y 0-218, map / battle y 220-377 (map lines and legend cut on
      every board, battle's round line gone, legend at the bottom).
- [x] Short statuses without full stops (Tom, 2026-11-10; v0.192.0).
- [x] Party view class / level line (Tom, 2026-11-10, v0.191.0): classes
      left ("Fighter 7" when it fits, else "F7/M9"), the state right,
      short forms when tight, colour coded; 2 px between members.
- [x] Screenshot findings (2026-11-10; v0.192.2): Darkness's 3D view
      lost its colours after a Companion tap - an NPC's picture loaded for
      the Party view sent its palette (the screen's now put back); the
      fight Map view's "Party menu" heading went with v0.192.0's map lines;
      the scan's "newer format - not playable yet" for Queen removed.
- [x] Queen outside Cergoth (save D) drew a black 3D view (v0.196.1): a
      save made in a 3D area loaded no map (the resume path wanted wall
      blocks its saves don't keep) - black view, steps going nowhere.
      Now its map again; checked against DOSBox (the original on the same
      save: the forest, F -> 4,2 at 11:01 - the engine the same), every
      other game's save D loads its map, Queen saveload / monkey clean.
- [x] Round 12 rule fix (2026-11-09, Tom: "the original does Bandage
      last"; with Quick Actions, not pushed yet): the computer's
      bandaging, found in each original's code - the bandage routine by
      the fight menu's 'B' (al = 1), its other al = 1 caller the AI's
      move-and-attack step, first thing there (party side, then moves 0):
      Curse GAME.OVR 0xC829 in 0xC7EC (the AI 0xBA77 calls it at 0xBC69
      after its target, moves and in-fight tests; routine stub ed:101,
      menu 0xB6DC), Secret 0xDC94 (151:10B, menu 0xCC01), Gateway 0xDEC1
      (FE:FC, menu 0xC097), Treasures 0xB575 (105:101, menu 0x9B17),
      Darkness 0xA71B (EC:101, menu 0x8E7E) - as Death Knights 0xAF23,
      Champions 0xD2A9, the Dark Queen 0x2E98B. PoolRad: the routine
      (GAME.OVR 0xA806 = overlay 0x9807 +0xFFF; its stub seg 0x35 exports
      only +0x7A / +0x127A) is called only near - 0xA7CD (the menu's B,
      al 1), 0xA11E / 0xA6D0 (al 0: the dying checks) - so its computer
      never bandages. The engine bandaged at the turn's start in the six
      DAX games: now the move step everywhere, none in PoolRad
      (play_fight.inc ai_step); rules4 bandorder on all nine (9/9).
      For the Project's rules facts: claude/rules_round12_facts.md (to write).
- [x] Memory audit of the screens that load rule tables (Tom, 2026-11-07:
      "Not enough memory sounds like a real problem"; not pushed yet):
      every screen in all nine games measured from save A (playsim
      SCREENMEM + heapprof) - none past 145 KB of the 150 KB budget, none
      left memory behind; the loads now make room first (make_room 8 KB,
      the magic tables may go at the party menu), log the numbers when
      they still fail, never keep two copies (the fight's drain table
      leaked the magic tables when they were loaded). Figures in
      CLAUDE.md's memory rules.
- [x] Side-steps (2026-11-06, Tom: Pool's city hall / Kuto's Well asked
      and held the party on a move away): a side-step's step script now
      sees the step's direction (SPEC 12). Pool checked by autodiff
      around both places; every other game's play test must check
      side-steps beside facing-dependent step scripts (doors "locked",
      wells, "you can't go that way", NO-MOVE 0x7EC9 squares) - a
      side-step away must not ask, a side-step into one must ask as a
      step forward that way does. 2026-11-15 (gaps): generic - the
      side-step sets the facing and the wall ahead to the step's before
      the step's script runs, and every game's script machine reads the
      facing live (ecl_vm's direction words 0x11 / 0x033D / 0xC04D), so a
      facing-dependent script sees the side-step as that step forward.
- [x] Rest messages (v0.196.2, from PoolRad's / Curse's code): every
      message of a step shown, each with its game delay (the engine showed
      a step's first only); the name (party-list colour) and words on row
      19, the spell on row 20 - read in all seven DAX games but Death
      Knights (v0.196.5, oracles/restmsg.py: the same routine in each).
      v0.196.7: Death Knights - Champions' routine byte for byte (GAME.OVR
      0x2F136; its words DS 0x257F / 0x2594, called from 0x280DC /
      0x28208); the Dark Queen in DOSBox (save A, camp at the Palanthas
      inn, a cast Detect Magic memorized again): "JORIS THE WISE HAS
      MEMORIZED" on row 19 in the text colour, the spell on row 20, each
      member's message in turn.
- [x] (v0.240.0: its "Casts a Spell" pages, damage-from pages (0x8F04's - damage_text) and 0xB14E's
      waiting pages wait table[speed] read from the program (profile delay_table, Page::qtable); the camp's
      "The Whole Party Is Healed" and "...interrupted!" too. fx_check W3 reads the table from DQK.EXE:
      fightfuzz FXCHECK at speeds 4 / 9, 131 such pages, 0 problems; Curse unchanged. Melee results keep
      game delay x 2; a target going down (0x2B075, its fall picture) not told apart.)
      The Dark Queen's second delay (found 2026-11-29): DQK.EXE 0xD380 =
      Delay(table[speed]), DS 0x1CD8 {10, 100, 250, 500, 1000, 1500, 2000,
      3000, 4000, 5000} ms, called at 0x65E7 / 0x6C76 / 0x920E / 0xB142 /
      0xB237 / 0xD353 / 0x59D6F - near "The Whole Party Is Healed", the
      rest's "repose is suddenly interrupted", the damage lines ("Goes
      Down", "is killed", "from Acid"), "Casts a Spell"; the attack's
      result page ends with the game delay or an overlay routine (0x2740:
      0xD55) by the fighter's bytes 0x18B / 0x64. The engine waits game
      delay x 2 on every fight page: tie each site to its page (needs the
      overlay map, as qhooks.py's), then follow the original's wait.
      Cheap draw win if needed: dirty columns as well as rows (a flight
      step pushes 320 / 480-wide rows for a 24 px picture).
- [x] (closed 2026-11-27: superseded by PoolRad's play-through to the end - the Project's claude/playthrough_poolrad.md) Pool full play test, side by side with DOSBox (part 1, v0.160.3:
      Phlan's civilized area, 17 fixes; part 2, v0.160.4: lists, wall
      ahead, Locked menu keys, monsters' valueless items). Part 3
      (2026-10-31): part 2's "facing north" placement and "Silver 144" were
      a wandering orc fight at 13,2 N (a replay ran into it) - no such
      bug. The original's placement is now dumped from dosbox-debug and
      matched square for square (kobolds 22 fighters, large orc 30, guards
      40, leaders 11); Pool gets its own placement (ovr11 +0x1577). Every
      slums fight fought side by side (kobolds, goblins, orcs, hobgoblins,
      large orc, guards, leaders, wandering orcs x3): XP totals and coins
      equal. Fixed: SURPRISE's result,
      the first member selected after a fight (Detect), the treasure's
      coin list (order, no Select, Exit -> Take menu, green prompt), the
      3D view after a treasure, THE END screen and the game's end, a
      monster copy's items reversed. Part 4: the slums finished (hemp
      market, Ohlo's potion, the guards, the 25th win) and the clerk's
      reward; training (cleric, magic-user) matched. Fixed: yes/no
      questions' start / colour per caller, the camp save's Quit TO DOS,
      0x7EC8 on a treasure without a fight, loot past 64 keeps the newest,
      Loot / Take Exits, the encounter distance in 0x7EC0 / 0x7EC1, script
      room zeros, spell list bar, first member after a hall, Memorize's
      screens (words, bars, starred list, Exit before the question), a
      rest's encounter (script first, no "rudely interrupted"). Part 5:
      the arena's duels built (CALL 0x8000 / 0x8001, ROLF; Curse's code
      the same, its scripts never call them) and matched side by side; the
      treasure menu after every fight; spell lists open on the page's last
      line; training keeps weight / movement; Pool's delay x 225 ms;
      Trade's picker / Overloaded; an engine save loaded by
      the original; the boat to Sokal Keep and its undead packs (placement,
      XP by the rules). Part 6: Sokal Keep finished (pale form / Ferran -
      LUX, the orc and hobgoblin force: 56 placed identically, the
      illusionary wall, the equipment, the frogs, the smithy's hammer,
      the boat back), the inn's rest, Cast in camp, Sell / Id / Buy, Halve
      / Join - all matched after fixes: the encounter picture at once,
      typed answers (column 1, white; the cursor kept - Tom), Quick clerics turn
      undead, fleeing fighters' way and "is forced to flee", "has found
      Treasure!" when all ran, first member at any treasure, Search /
      rest highlights, the camp text after a rest / Magic, the camp
      picture at Cast's on-whom, the shop's wrap / Id's
      timed word, payments as platinum + odd gold (Buy, Id, cures), yes/no
      questions not carrying a highlight. Part 7 (HP 250 party): Kuto's
      Well (lizardmen 31, the buildings' kobolds, the well, the
      catacombs, Norris the Gray's bandits), ECL1 block 18 (Bane's
      shrine, the robed orc, the Pitt, a locked door), Stojanow Gate
      (wagon, bugbears, the volleys), into ECL4 block 2 - all matched
      after fixes: record 0x113 / 0x114 after a fight (every round's
      start sets them for all, the fallen keep them), the encounter
      picture comes back after a fight, Knock at a passage-3 door with a
      magic-user in the party, a script DAMAGE's lines (white, from
      column 38, HP line by line, position line off) and its PRESS
      <ENTER>/<RETURN> wait. Undead fights' XP still differs by the
      dice (rules now the same). Part 8: the Textile House (ECL4 block
      2: the thieves' well and Restal, three hobgoblin fights, the man
      in chains - Free / Parlay x5, Skullcrusher's ogre and the iron
      box; placement identical, XP and coins equal) and Mendor's Library
      (2:15: the kobolds' map - entry 10, the stacks' books - entry 7,
      the spectre; teleported in past its locked doors) matched after
      fixes: a PICTURE missing from the area's PIC file leaves the
      sprite, Pool / Curse PARLAY's prompt " ", a LOAD CHARACTER past the
      party forgotten at WHO / the script's end (all games), Pool's map
      edge (past an edge = the far edge's first square; none in blocks
      0 / 10). Open: Grishnak's temple (block 2, 3,11) - the original's
      party (HP 250) lost twice from the same save, the engine won 6 of 6
      seeds (Hold Person / "slays helpless" rules read the same; suspect
      the Quick members' choices - bandaging, targets). Not reached:
      Cadorna's reward (the box in hand: Phlan's watch takes it), Valjevo,
      the cemetery, the Kovel mansion, the council's later commissions;
      Scribe (no scroll); a cleric level-up with 2nd-level spells. Pool
      has no Fix. Tom's "pushed back out onto the street after a
      merchant": not in Pool - DOSBox, the general store 9,11, the arms
      shop 8,11 and the Temple of Tyr: Exit (or No) leaves the party on
      the shop's square, same facing, as the engine; check it in Curse /
      Secret / Darkness. Part 9 (Tom's board, goblin fights; every
      game): the attack pose drawn over the ready pose and the turn's
      box (both icons at once) - now on the ground, as the original's
      0x74572; "Surrenders" with the panel already saying unconscious -
      now shown while it stands (no turn box), then off the field (the
      original's 0x644A7; both seen so in DOSBox, the slums' orcs). Then:
      Grishnak's temple - the computer's multi-target spells took one
      target (Hold Person's aim 6: the original picks (aim & 3) + 1 at
      random; DOSBox holds two from one cast; the engine now loses 2 of
      6 seeds there too); after the last enemy goes the round goes on
      (the rest act, then Continue Battle) and a surrender's panel stays
      (Tom's "unconscious" at Continue Battle); View works the character
      out first (weight after training); Pool's View shows the portrait
      where the state word 0x7F12 is 3 (Phlan, GAME.OVR 0x21537); View -
      Spells without "Choose Spell:". Matched: Kuto's Well -> slums (a
      wandering orc fight: XP 180 each both) -> Phlan, Cadorna's and
      Norris's rewards at the clerk (208 + 833 XP, coins), the
      commissions list, training Brother Sean to cleric 2 (HP, 3000 XP
      cap). Open: (a) the hall's party menu - DOSBox shows the first
      member lit on entry but moves from the old selection, and keeps it
      after Begin (part 4 saw it reset after Darkstar's training - the
      engine resets at Begin); (b) a computer's spell with no target:
      the original loses it ("Spell Aborted"?), the engine tries the
      next; (c) 2nd-level cleric spells need cleric 3 (Sean at the 3000
      cap). Part 10: (a) settled - the original keeps the selected
      member at Begin (cleric and magic-user halls, after training /
      learning / Create; the engine's reset undone); its "first member
      lit" is a display lag: after a script's LOAD CHARACTER loop (the
      proclamations at 4,3) its panel lights Bakshi while the selection
      is still the old one (Home / End move from it) - not copied (the
      engine lights the real one). (c) done: cleric 3 by training and by
      poked records; Memorize works a 2nd+ level caster's counts out
      again (level 1 keeps the record's); Wisdom 18 cleric: level 1 -> 3,
      2 -> 4, 3 -> 4 + 3 - the original's exactly (Tom's question). Also
      fixed: a spell list's Next stops at the last full page, the
      highlight keeping its line; the camp's text after View (empty) /
      Magic's Exit (kept when nothing covered it); Create's pick lists
      (heading hidden under the shared top line, "Exit" alone, Return /
      a tap takes the line). Matched: Create (race ... "Keep this
      character?", name, icon, saved .CHA), Remove / Add, Modify (DOSBox
      moves with Up / Down, not Home / End), the commissions list.
      (b) done (part 11): the computer's spells by their row's byte 14
      (Curse / Pool, Facts::foe_byte) - own-side ones at itself, cast
      again while on (the engine had sent aim-4 own-side spells at the
      enemy); Cure Light Wounds at the hurt one next to it, a body
      lying there of either side (Game Fixes: own side only, SPEC 12).
      Part 11 also: Pool's COMBAT clips the distance to the party's
      sight (Sokal's frogs), NEWECL forgets the selection to put back,
      PICTURE 0xFF takes a sprite away. Matched: Sokal Keep finished
      (Ferran, the stands, the boat back), its reward at the clerk
      (1308 XP), the inn's rest, the city hall locked after 14:00.
      Part 12: Tom's tavern brawls - the rule (a tale, then RANDOM 3
      = 1: one in four; Grab at the pickpocket) and the fighters
      (11 + 11 + 11 + 13, all placed facing south) match DOSBox; the
      dice were unseeded (the same tales / brawls / rolls at every
      Play) - seeded since 8e6bbf6 (Curse and the rest share it).
      (d) settled: the slums' kobolds load to the cap (63) in both,
      the original leaves 4 out at placement, as the engine (fighter
      table identical). A brawl entered facing east: 17 against 18
      in both (same squares). (c) settled: the city hall's last
      member is block 0's "MAD MAN" roll (RANDOM 19) - a NEWECL keeps
      the selection its loop left, as the engine. The slums' locked
      doors (Pick / Bash), Kuto's Well crossed, Podol's auction
      (Disguise, comments, a bid, the disguise blown, cancelled)
      matched; 77119bf a PICTURE counts as the encounter's picture
      shown (Curse: check). Open: (e) a leader's loot order [closed 2026-11-27: settled in
      the Project's playtest_poolrad.md - ovr4 +0x5B7 / ovr6 +0x10A's order, the engine the same].
      Part 13: matched the clerk after the cancelled auction (208 XP,
      250 gold + 200 platinum, the bishop's new commission), the
      bishop and Dirten joining, the harbour's boats and payer, the
      wilderness (steps, the city's west / east / north edges), the
      merchants' surprise, the graveyard's entry and its 63
      skeletons (199 XP each both), the northern gates, the Kovel
      block's Black Hand patrol (Flee). Fixed: the wilderness screen
      drawn by the menu (not before; rope at 16,16; the rider twice),
      CLEARBOX only clears there, the 3D frame back on leaving, a
      load there; ADD NPC on the party's side (Dirten was an enemy);
      View: no Trade for an NPC; wilderness encounters' sprite;
      the treasure screen's / camp's frame there; the main loop's
      redraw by state (DS 0x4432 / LOAD FILES + PIECES). Curse: check
      ADD NPC's side byte and View's Trade for NPCs. Not reached: the
      Kovel mansion inside, Valjevo, Scribe (no scroll yet), later
      commissions. The Add list's order (DOSBox: the newest .CHA first) not
      checked further [closed 2026-11-27: the original lists the folder in the DOS search's order - the disk's,
      not a rule; the engine lists by name on purpose (a card's FAT order is arbitrary)].
      Part 14: the Kovel mansion - the wealthy block's guard rooms
      (eight orcs, the hay beds' orcs: 21 / 18 XP both), the patrol's
      Advance / Parlay (Nice: they wander off), the mansion (ECL3 14,
      north edge of block 24): locked doors (Pick per member, a failed
      Pick -> "Bash Exit", Bash), the thieves (let go / attack), the
      weapon pile's gas ambush (524 XP), the chase (225 x7 / 263 x6:
      Dirten dead in DOS - by the rule), the files (journal 38, 51),
      the scythes / needle / gas (find traps d100, Avoid / Disarm,
      who disarms), the scroll cabinet, the jail (journal 48), the
      loot room, the three cabinets (journal 23, 14; Pick / Break),
      the rugs - matched. Fixed: a377139 DAMAGE lines past the text
      window wait (white press words) and clear; adb5b86 SPELL (0x3B)
      always "first member, place 1" as the original's uninitialised
      byte (Cast Knock opens), the real search with Game Fixes
      (SPEC 12); b584fd5 "has no copyable scrolls" timed and cleared.
      Scribe: Darkstar (level 1, untrained) has 2 MU scrolls - "no
      copyable scrolls" in both; a real scribe needs a trained magic-
      user. Not reached: the caskets (6,7), the map (4,5), back to the
      clerk / the bishop, the graveyard's inside, Zhentil Keep,
      Valjevo. Curse: check its SPELL op (the engine reads rec 0x1F +
      k, the list is at 0x1E) and its DAMAGE page break.
      Part 15: the rest of the Kovel mansion - the four caskets (find
      traps, Avoid / Disarm, needle / dart / powder / 12 darts: DAMAGE's
      save and to-hit forms, the "PRESS ANY KEY TO CONTINUE" paging of a
      line that overflows mid-line and the blank line after an exactly
      full one; Pick / Break; 428 / 314 / 107 / 714 XP), the crude map
      (journal 29), the clerk's mansion reward (164 XP, then the
      graveyard commission: Yes -> 2000 XP, a +1 +3 vs undead two-handed
      sword, 3 clerical scrolls; the nomads' commission new),
      Darkstar's MU training (level 2, a spell learned; HP d4 by dice),
      Scribe on both sides (Bakshi: "YOU ALREADY KNOW THAT SPELL" timed;
      Darkstar: unidentified MU scrolls -> "no copyable scrolls"), the
      arena's partner question, the harbour WEST boat, wilderness
      encounters (driders: party destroyed in DOS by Sleep - avoided by
      re-syncs; kobolds 65 / 48 XP by dice), the graveyard's entry and
      a skeleton surprise (155 / 84 XP: the engine's turned skeletons
      fled - by dice). Fixed: ab240cc the step's position line drawn
      again before "Locked." after a DAMAGE took it away. Open: (a) [closed 2026-11-27: the original's
      script menus scroll the party list on an arrow key (coab ovr008 sub_317AA -> scroll_team_list); the
      engine's Left / Right move the menu's highlight, Up / Down the party list - Tom's cursor keys] the
      original's Right arrow at a script Yes / No menu (the thieves'
      trainer, Phlan 9,0) makes the first member selected (View shows
      Bakshi) - the engine keeps the selection; cause not found (the
      select routine at START 0x38C9 handles End / Home only). (b) The
      thieves' rooms 11,2 / 12,3 / 13,6 / 12,7 not repeated (the same
      script, both choices compared in part 14). Not reached: the
      graveyard's scripted squares (voice's gifts 8,2, crypt 12,4,
      tower 15,6, the paladin's wraith 15,8, the vampire 14,0, mummies
      9,11), Zhentil Keep, the pyramid, Mendor's library, Valjevo.
      Part 16: the graveyard - skeletons / zombies (surprise both ways,
      Flee, Advance -> Parlay), 1600 XP zombies, then wights (DOS
      destroys the level 1-2 party by drain, the engine too: THE END)
      and the mummies at 9,11 (party destroyed in DOS; the engine's
      turned mummies, immune to plain weapons, flee forever - open,
      see below). The graveyard's north (voice 8,2, crypt 12,4, tower,
      wraith, vampire) is behind the tower's wights at 9,5 - out of
      reach for this party. Matched: training (cleric / MU / fighter /
      thief halls: one level a visit, XP capped below the next, 1000
      gold, HP dice told), the spell to learn, the arena's partner
      (RANDOM 250 picks the NPC), Id at the shop (200 gold), Scribe's
      "can not scribe" (timed), the clerk's commissions, the harbour's
      BAY boat, wilderness kobold surprises (Flee), the nomads' camp
      (wire / crowd, parlay, feast, journal 55, two nights, "stay and
      fight"). Fixed: 3dd05d1 an NPC joins as Pool's load makes it
      (icon size / d6 colours, Random(256), portrait by class die,
      class values - THAC0 19); 175bcce Scribe's list in the items'
      order; 6962fd0 the nomads' tents' test (0x4C9F == 0 -> grass);
      ea4ebd6 ECL CLOCK (0x34) doesn't move the clock (Game Fixes:
      it does; SPEC 12); 6e120dd CAMPING with the view blocked;
      d56bcf6 CALL 0x2C90 redraws only after the block's LOAD FILES /
      PIECES; 26f3284 SPRITE OFF only while a sprite is up. Open:
      (c) a fight whose turned undead can't be hurt and can't get
      away never ends in the engine (their 0-damage blows reset the
      15-round rule) - DOS not seen (its cleric didn't turn them) -
      fixed by the rule tests: a cornered one fights where it stands
      (coab's moralFailureEscape);
      (d) with 8 members DOS's party-menu redraw after End / Home
      blanks "CREATE NEW CHARACTER" (cosmetic, not copied). Resume:
      the nomads' kobold war (save G, ECL7 17, after "stay and
      fight"), then Zhentil Keep, the pyramid, Mendor, Valjevo. Curse:
      check ADD NPC's icon / portrait / class values, Scribe's order,
      CALL 2E10 / SPRITE OFF conditions.
      Check in Curse's play test: spell-list paging,
      the camp text after View / Magic, Create's lists (Curse has the
      same list routine?), Begin's selection, View - Spells' prompt, PARLAY's prompt, Knock at a door's second locked
      kind, the DAMAGE lines' look, the Quick cleric's turning, the
      flee way, "is forced to flee", Curse's payments (Buy / Id / cures),
      the press words, word wrap,
      load path, camp picture / Quit to DOS, View prompt, shop and temple
      layouts, the list routine, movement keys at the Locked menu,
      monsters' valueless items, part 3's: the
      selected member after a fight, SURPRISE's result, the coin list,
      the placement routine, copies' item order; and part 4's: yes/no
      start / colours, Loot / Take Exits, 0x7EC0 / 0x7EC1, 0x7EC8; part 11's:
      the computer's own-side spells and Cure Light Wounds target
      (coab agrees - check it plays), PICTURE 0xFF over a sprite, NEWECL
      and the selection, COMBAT's distance against sight.
      Decided (Tom, 2026-10-31, v0.160.9; SPEC 12): Quick lasts one fight
      (part 3's carry-over undone), typed fields keep the cursor ("How
      much", script questions), lists stay lit while a question asks
      (the unlit lists of parts 3-6 and Gateway's / Darkness's undone).
- [x] Code review follow-ups (branch review-fixes-engine, 2026-10-31):
      (a) done 2026-11-14: the Dark Queen's reroll (DQK.EXE ovl 5 +0x1A90,
      file 0x3BF50) clears the slots (0x24 bytes at 0x167) and ORs the
      cleric list / magic-user spells into the known bits (0x157) -
      nothing clears them, so a previous roll's spells stay, as the
      engine's queen_roll (its race adjustments are real there, unlike
      Champions' / Death Knights': the engine's too). (b) done 2026-11-14: Death Knights'
      LOAD CHARACTER | 0x80 never removes a member (its second flag, DS
      0xDB60, is never set) - as the original; no script relies on it (the
      events sweep, every block of ECL1-3 with a trace on a removal asked
      after the name's clearing: none). (c) done 2026-11-14: the Dark Queen's QSV
      header's bytes 11-12 are DS 0xCA05 (the writer 0x36307: 5 bytes DS
      0xC9F0, words 0xAE67, 0xAE57, 0xCA03, 0xCA05, then the count) -
      read back by the loader and used nowhere else: 0 from a new game;
      the engine keeps the loaded one (also 0). (d) done 2026-11-14 (v0.196.49, budgetx with the
      per-copy items): Curse 134.2, PoolRad 135.8, Darkness 150.2,
      Champions 136.4, Knights 136.4, Queen 143.7, Treasures 152.4 KB of
      the 153.6 - the Thenols run's own env wasn't kept.
- [x] Claude (2026-11-14, events sweeps under ASan, all nine games: no
      memory error left after v0.196.49): Treasures ECL1 blocks 21-31
      (the Red Dragon Trading Lodge's tales, block 31 square 0,3): the
      sweep went round tale -> "press a key" -> the tale again. The
      script after the key (0xB101) sets the party back on the square it
      came from (SAVE [0x17] / [0x18] to x / y), CALL 1, and runs the
      step's event dispatch (0x8906) there - a real step in (the playsim:
      a save beside it, F, a key: back at 1,3, no more tales) ends it;
      the sweep's own placing left "the square before" on the event
      square itself. Not the engine's. The other sweep problems are its
      own too: fights out of its time at Speed 4, god mode against
      monsters the party can't hurt, the Dark Queen's debug variable
      setter.
- [x] Memory, next cuts (measure each with heapprof): the party's unused
      member slots (1.7 KB each) - done v0.203.1: party::Members makes a
      slot as it's first written and gives back those past the party
      (pt->trim at the party's end, the demo, every 5 s while exploring -
      never inside a join); the fight budgets' highest points (save A):
      Curse 133.8 -> 130.7 KB, PoolRad 135.4 -> 132.5, Darkness 149.8 ->
      147.1, Champions 136.0 -> 133.1, Knights 136.0 -> 132.9, Queen 143.3
      -> 140.2, Treasures 152.0 -> 146.9 (ASAN: saveload, monkeys, fuzz
      clean). Data's words read on demand: the spell names' read buffer
      already in 1 KB pieces (load_magic, checked 2026-11-13).
- [x] The plain C5's scan: "The Unlimited Adventures journal couldn't be
      processed (card full, or not enough memory)" (the Companion's) - moot
      since 2026-10-24: the scan passes Unlimited Adventures' folder over
      (library.cpp), so its journal is never made.
- [x] Dark Queen on the classic boards (2026-11-15, v0.203.2): QEMU's
      2.8" ILI9341 (the classic ESP32, no PSRAM) plays its demo - the
      scan (its 8 songs rendered, 85 s in QEMU), the title, the story, the
      3 NPCs and the 3-against-13 fight to its end: heap lowest 23 KB, the
      largest block 27 KB in the fight; the loop's stack was down to 896
      bytes at the fight's start (then a QEMU panic) - q_draw_view's three
      file readers, q_draw_frame's / q_pm_hide's two and q_icon_screen's
      one now on the heap (HeapSrc): 1,312 bytes left at the lowest, no
      panic. (QEMU's "not enough memory to hold the sound": its build has
      no sound output.) The EGA screen's 16 colours: DQK.EXE sets the
      palette registers from any colour part with entries under 16
      (0x178E2, in its EGA modes "ega16" / "ega64": each channel's (v + 8)
      / 17, its top two bits the 2/3 and 1/3 levels; the VGA DAC at 0x5266)
      - modelled (hlpic::Colours::regs, play::palette on the 16-colour
      canvas); TITLE's own 16 come out as the standard 16.
      Dark Queen on the classic boards: try it in its own EGA mode (Tom,
      2026-10-12) when we get to the Krynn games. Decided (2026-10-24,
      branch darkqueen, queen_facts.md): its EGA install's pictures are
      the VGA ones through each picture's own EGA table, pixel for pixel
      (not dithered by the installer) - the engine reads the GOG VGA files
      and draws them in 16 colours itself (no EGA install, no scan step).
      Open: the 16 colours' RGB on the EGA screen for pictures whose
      colours start at 0 (TITLE's: their own 16?) - check in DOSBox.
- [x] (2026-11-29: long done - the Queen plays end to end, played through 2026-11-27) **Dark Queen of Krynn** phase 3+ (Claude; facts queen_facts.md +
      queen_facts_2.md, its section 12 the plan). Done in phase 2 (branch
      darkqueen2): DQK.EXE as a plain MZ (data segment file 0x63A20), the
      profile (being built), maps of any size, the 3D view / area map /
      frame from its files, GAME.FON's text, ECL.GLB scripts in the VM,
      QSV saves and its characters, Load from Death Knights - the Play
      Test (Dev Tools) walks the forest after Palanthas. Next: the
      menus as its buttons, the title, picture animation, the far band of
      the 3D view, items / effects / spells, View, fights, sound, 256
      colours on the PSRAM boards. Undecoded: picture kinds 0x03 and
      0x19, SOUNDS.GLB's DIG4, colour cycles.
- [x] Darkness's EGA mode: how the original's EGA.DRV turns VGA pictures
      into 16 colours - done in v0.118.0 (each palette entry's EGA nibble,
      `pic::draw_vga_block`; DOSBox's EGA mode matched pixel for pixel -
      SPEC 6d); closed 2026-11-15.
- [x] Party names in the originals' colours (Tom, 2026-11-14, v0.200.7): the
      chosen one white, the others cyan (was gold / cream); the map's secret
      doors' S and the legend's "S: Secret" cyan (doors stay gold).
- [x] The 320x240 Map page (Tom, 2026-11-14, from the mockups; v0.200.8): the
      map at 11 px a square in the corner, its legend under it ("Locked" red,
      "Secret" cyan - no "Red:" / "S:", Tom), the Party view beside it (icons,
      the panel's own rows; Enhanced Map/Party Display Views on).
- [x] Checks 2026-11-15 (v0.200.6): fight budgets after the day's merges
      (BUDGET=150, 153,600 bytes): Curse 134,203, PoolRad 136,043, Darkness
      150,601, Champions 136,599, Knights 136,420, Queen 143,726, Treasures
      152,400 - all within (each ~0.5 KB up on round 11's); the Dark Queen's
      ending (playsim WINPATCH=1, heapprof): the heap's highest point 114.8 KB
      - below a fight's; the yellow trainable class on the real firmware
      (the 5.0" in QEMU: LEDERA F4/M4 at 22,000 XP - "F4" yellow, "M4" white).
- [x] QEMU: the cache-error panic inside play::open - not seen again
      (2026-11-15, v0.200.3: Curse's Play in the 2.8" classic build three
      times, no panic; Play free 84 KB, largest block 64 KB, loop stack
      1.7 KB never used). What remains is Espressif QEMU's own panic at
      boot, before the firmware's first line (one boot in a few;
      run_qemu.py starts it again).
- [x] Music on the classic board (2026-11-15, QEMU 2.8" ILI9341, v0.200.0):
      the scan renders the Dark Queen's 8 songs (the longest 64 s of
      music in 24 s) and Champions' - the lowest free heap during the
      scan 55 KB, loop stack 2.2 KB never used; no crash.
- [x] Screens on the real firmware (2026-11-15, the 4.0" S3 in QEMU,
      qemu_shots.sh): the Companion's Map and Party views, the Quick tab
      (open, Spells, the NPC's row, Bandage First, help), Settings and
      Cheats - all drawn right.
- [x] The Dark Queen's own scroll bundles (2026-11-29; the Project's claude/queen_bundle_facts.md): DQK.EXE
      carries Secret's bundle code (type 0x49, the scrolls chained at item +0x39 and written after the bundle's
      17-byte record; cast from a bundle 0x59AEE, Halve, Sell, Id's "Fool! ...", the vault's limits) but
      nothing in the game makes one: its Join (0x5EB8A) only piles identical items - in DOSBox a Cleric and a
      White Mage Scroll stay two scrolls -, no ITEM.DAT row is type 0x49, Death Knights (its import) has none.
      The engine needs nothing for the original's play.
- [x] The Scroll Bundles Enhancement for the Queen too (Tom, 2026-11-29: "for all games") - v0.240.0. DQK's
      own format would have lost the scrolls in the original (its loader 0x338BF drops every type 0x49
      bundle - DOSBox: Lenduira's bundle and both scrolls gone), so the save holds the scrolls and
      QBUNDLEx.TXT the groups; the original loads the engine's save with both scrolls (DOSBox), the engine
      rebuilds the bundle (playsim: Join, save, load, Halve; test_dax).
- [x] Secret's years: its clock ages everyone a year at 100 years (DS 0x4C0A, GAME.OVR 0x2B912) - v0.226.1:
      `OpSet::year_limit` (Secret 100; Curse / PoolRad / Gateway / Champions 256 from their limit tables -
      every DAX clock ages everyone at its limit), Age with Time covers Secret.
- [x] Halve's new pile: right after the item in every game (v0.226.1; the eight DAX games' GAME.OVR Halve
      links it in after the item, the Dark Queen's the same - DOSBox, 2 Javelins +2 -> 1 + 1 in place).
- [x] Secret's New Verdigris after the end (4CD9 = 1): the shops' scripts show "SHOP KEEPER AND MOST OF THE
      TOWNSMEN ARE OUT DANCING IN THE STREET" (ECL1 block 16 0x8783) - the engine follows (playsim, 2026-11-28).
- [x] **Pools of Darkness** (wrapped up v0.226.7, 2026-11-28 - every open point below done or explained; started 2026-10-17; facts: the Project's
      claude/darkness_facts.md; SPEC 6d). Done: the survey (program and
      overlay layout, files, saves, the scripts' operand counts);
      v0.118.0 the profile (Play off), scripts' counts, the title in its
      EGA colours. v0.119.0-v0.122.0: record, saves, party menu,
      Load, the 3D view and frame, the scripts' memory, Begin into
      Phlan. v0.123.0: event pictures (PIC1 animations, BIGPIC).
      v0.125.0: exploring menu, camp, View, item names. v0.126.0: the
      items screen. v0.127.0: the rule tables. v0.128.0: magic (camp
      screens). v0.129.0: sounds (ZOUNDS samples, SOUND op; Tandy = the
      SL / TL DAC, PC speaker as IBMSND.COM). v0.130.0: training (not
      compared with DOSBox: the hall's screen). v0.131.0: Secret's
      characters (Load / Add; Malachite's HP: done with creation).
      v0.132.0: approaching monsters (SPRIT1; compare with DOSBox when
      one is met).
      v0.133.0: the overland (matches DOSBox).
      v0.135.0: shops, temple, treasure, vault (open: the treasure-only
      result screen, Restoration's cheapest class, Remove Curse's words,
      Vault Items' way back, Raise Dead's stats recalculation).
      v0.136.2: the icon gallery shows Darkness's parts (VGA CHEAD /
      CBODY with their see-through plane). v0.137.0: camp Alter (Order,
      Drop, Speed, Level) and Darkness's own icon editor (camp, creation,
      the gallery's Edit) - matches DOSBox. Open: the party menu's Drop
      Character should ask "Pick Character Select" first (the same
      routine in the original); Darkness keeps the menu highlight's place
      in every menu - the engine does it in Alter / the editor only.
      v0.141.0: PLAYABLE (Play on its page; Tom, 2026-10-23: "finish
      Pools of Darkness") - its own level drain, camp spells, the gazes'
      pictures, Kalistes' weapon, the beholder's pick, menu highlights
      everywhere, the party menu's Drop pick, the overland fight's field
      (its own outdoor builder), Game Fixes: Power Word Kill, dragon fear,
      the bulette's leap, Remove Curse's slip, Resurrection's Con. Open:
      Protection from Fire in fights a plain effect; Secret's
      camp picture while asking whom (not checked).
      v0.136.0: fights. v0.138.0: the missing rules - Turn Undead's
      table, the 6th-9th level spells (Monster Summoning from a reserve
      of 10), dragon fear, Otto's, Kalistes' weapons, vorpal, blessed
      bolts, the gazes, beholders' rays, the burst sound, the Aim / Speed
      words (as DOSBox); monster records shared per group (Darkness's
      budget fight 145 KB). Open: the arena's third south ogre (31,19)
      against the original's (33,18) - its rank widths (DS 0xA7CE / 0xA7CF)
      are left over from an earlier count (facts R17); Darkness's own
      level drain (the engine uses Pool's with Darkness's words); the
      gazes' pictures (COMSPR 0x2D / 0x32); Kalistes' weapon on row 23;
      the beholder's ray target (the original's picker, ovr 0x23130); an
      Energy Drain check.
      Reviewed 2026-11-28 (v0.226.2): DONE before - the treasure-only result screen (v0.136.0, 127,966 as
      DOSBox), Restoration's cheapest class / experience (v0.214.9, Unicorn), the Drop pick and the highlight's
      place (v0.141.0), its own level drain, the gazes' pictures, Kalistes' weapon, the beholder's pick, Energy
      Drain (behave darkness drain), the camp's picture while asking whom (darkness_left_facts L6, pixel for
      pixel), turning by skill level and the computer's turning (01d8454), the random item (TREASURE / SHOP
      row 0xFF: the 3-spell magic-user scroll - dk_add_rows), the sprite (VGA check 7,744 / 7,744). DONE now:
      the temple's Remove Curse runs the spell's routine (its slip on 0x2B with Game Fixes off, the curse with
      them; "is un-cursed" / "has an item un-cursed"); its Raise Dead recalculates the Constitution's hit points
      as the spell (Clarissa 120 -> 1/113 with the 1E Rule off, as DOSBox); Vault Items' Exit back to the vault
      at once, its highlight where it was; Protection from Fire in fights as in camp (a ranger the row's effect
      for the caster's level, others Resist Fire's - Treasures' and the Dark Queen's fight tables too); the
      training hall's "NOT ENOUGH EXPERIENCE" (DOSBox: Phlan's hall at 6,2, the menu line, then the screen
      redrawn). LEFT: the arena's third south ogre - the original's rank widths are left over from the fight
      before (stale memory, not reproducible); the temple Remove Curse of Treasures / Death Knights (their
      temples' code not read - the cure as before).
      DONE v0.226.7 (DOSBox side by side, save A's party, Abagail given 3,000,000 experience, Phlan's hall at
      6,2): the "will become" page ("ABAGAIL WILL BECOME: A LEVEL 13 MAGIC-USER"), then 92 -> 93 hit points,
      1,500,000 experience, level 13 - the same in the engine; "Do you wish to train?" now lights Yes as the
      original (GAME.OVR 0x18D54); Human Change Classes is on the hall's menu wherever Train is (the original
      checks the member once picked - one who can't change: nothing, DOSBox); the party menu's Exit to DOS asks
      "Quit to DOS" Yes No, then for a party not saved since its last choice "game not saved. quit anyway?" -
      No asks Save Which Game and quits after it (or after Esc there) (GAME.OVR 0x146A6, DOSBox); the camp's
      Save asks "Quit to DOS" after the save, also when the save was left by Esc (0x1064F, DOSBox). The learn
      list starts on its first line (the original: its last) - Tom's highlight rule, kept.
- [x] v0.234.0 Treasures / Death Knights: their party menu's Exit to DOS and camp Save are Darkness's code
      (Treasures GAME.OVR 0x19D4A / 0x148D2, Knights 0x15505 / 0x117DB): "Quit to DOS " on No, then "game not
      saved. quit anyway? " - No saves and quits. Knights' "do you wish to train?" lights Yes (0x19959). Treasures'
      hall asks something else: **"Pay N platinum for training? "** (Yes first; 200 platinum a class trained -
      0x1E499 / 0x1E5A0), the trainee pays; without it **"Who pays N pt? "** over the party, asked again for one
      without, Exit: no training (0x1E5C9 / 0x1E633; its pay routine 0x31DAD: the platinum less N) - the engine had
      trained free. Free with the Trainer cheat / the game won (the engine's train_free). Both temples' Remove
      Curse call the spell's own routine as Darkness's (Treasures 0x496B -> 0x36353, Knights 0x45BB -> 0x2CD27):
      0x2B taken, the curse with Game Fixes' Remove Curse. Checks: behave darkness / treasures / deathknights
      ONLY=train,quit,temple.
      Gateway DONE v0.227.0 (GAME.OVR, DOSBox): the party menu's Exit asks "Quit to DOS " then, not saved since
      its last choice (0x6BA2), "Game NOT saved.  Quit anyway? " - No saves (Save Which Game) and goes back to
      the party menu, it doesn't quit (0x26D3D-0x26DAB); the camp's Save asks "Quit TO DOS " after the save or
      its Esc (0x21A3D). Those, the party menu's Drop / Are you sure, Alter's Drop from party / last member's
      quit and the temple's cure anyway are its second question routine (0x116:0x3E) - they start on No
      (DOSBox: Quit to DOS, Game NOT saved, Drop NAME forever?); its other questions on Yes as before (Train's
      too: 0x116:0x39).
- [x] Darkness 256 colours on the S3 / C5 (merged, branch darkness-vga):
      matches DOSBox's VGA mode. DONE 2026-11-15 (playsim, both depths):
      the overland arena fight - 6 against 1 on grass, the monster there,
      the map back after; was: the overland arena fight (jumper ->
      Arena -> Overland -> Prime, river No, monster 10 x 1) gives an
      all-river field with no monster and an empty frame after (EGA
      too; DOSBox: grass, the monster, the map back); the VGA fight's 40
      field tiles (23 KB) in internal RAM - one block would go to PSRAM;
      a Settings switch for EGA on the S3 / C5 (Claude: not now - Tom's
      rule is 256 colours there).
- [x] Tom's tests 2026-10-24 (v0.145.1 / v0.146.0): the C5's sound line
      stays at the middle (v0.145.1 - Tom to listen again); Gateway's
      ready-made characters (the SNEG copy's 12 .GUY; GAME.CFG's first
      folder line; no saved game ships with either release), Modify on new
      characters, the icon gallery's first page, Sling / Magic Hit sounds
      (the original plays the Miss sample - Game Fixes: the magic and
      missile sounds), the journal's Introduction (Gateway and Treasures,
      entry 'I' 1 - Rescan needed); a Loading screen on Play; one menu
      highlight rule for every game (white box, first word, the place kept
      after Select - SPEC 12); Treasures' Valhala Inn (a script CALL's
      operand - Darkness's Rolf tour fixed by it too). Tandy / PC Speaker
      in the recorded-sample games: only grain differs (told Tom).
- [x] Tom (2026-10-24): Gateway's Modify drew the changing number on
      Curse's rows - Gateway's View layout now (v0.146.1).
- [x] Slow game starts (v0.148.0): each program unpacked once into
      _CYD/<folder>/PROGRAM.BIN (by the scan, or the first Play on a card
      scanned before); QEMU: Play to title 6-35 s -> about 1 s.
- [x] Tom: Gateway test characters - dropped (Tom, 2026-11-29: "I'm not doing that"). Claude's side stands: every
      item of the game 1,924 checks and the three characters 104 checks, 0 failed (2026-11-29).
- [x] v0.254.0 Gateway in its VGA mode (Tom, 2026-11-30: "finish it"; SPEC 6e, the Project's
      claude/gateway_vga_facts.md, tools/devkit/gwvga): on every 256-colour screen (PSRAM boards, the port, the
      app; the classic boards EGA), always - as Darkness / Treasures / Queen, no switch. Pixel for pixel = DOSBox VGA
      (titles, 3D view, camp, wilderness water); the fight's field = EGA's. Not seen in DOSBox: a VGA fight, the
      title's fades.
- [x] The originals' mistakes the Companion lists - v0.255.0: Secret's paladin at 15th and the Dark Queen's paladin's
      4th-level spells past 18th are new Game Fixes; the Dark Queen's saves past 18th and Gateway's thief skills were
      fixed already.
- [x] v0.151.0: the journal viewer (Column / Whole, Turn for maps,
      pieces at their own widths - Treasures' introduction; the book a
      column at a time; grey print to black, paper threshold 232, cubic
      scaling; GOG map entries from the Companion's JE pictures when
      there; a Rescan remakes JOURNAL.DAT) and the party menu box
      (v0.150.0) from the list below. Tom: check Treasures' map J1.
- [x] v0.236.1 Death Knights: Blink cast in camp says nothing (DOSBox 2026-11-29: Celeste's camp Blink - the
      spell spent, effect 0x25 for 7 in the original's save, no words, where Haste's "is hasted" shows); the
      engine's said "is blinking" (Gateway's taken over). kDeathKnightsCamp 0x2D's word 0. v0.237.0 (Tom,
      2026-11-29: "consider it a Game Fix, but show 'is blinking'"): Game Fix Blink's Words (kFixKBlink,
      CampSpell::word_fix) - on: "is blinking", off: as the original; host test both ways.
- [x] 2026-11-29 Death Knights: Soth's fight on Quick in the original (DOSBox, the play-through's save kn_f3_6 -
      the engine's own save, loaded by the original - walked FFFLFFFLFFRFF, Quick for everyone): the party wiped
      out, as on every seed in the engine. The fight is that hard on Quick in both; its parts (the death knights'
      15th-level Fireballs v0.203.1, Soth's fear each turn v0.196.49, the AI's casting round 20) were checked
      against the program before.
- [x] v0.154.2: the Krynn games' race adjustments at creation - the
      originals never apply them (the code tests a loop counter left at
      Human; DOSBox: Champions' kender Dex unchanged): Game Fixes on only;
      the young-Wisdom -1 (Secret's rule) now in Champions / Death Knights.
- [x] 5.0" 800x480 IPS capacitive S3 boards (Tom: a Hosyond and a
      Freenove FNK0115Q, 2026-10-30): board file built (branch board5in,
      env `cyd50s3_cap`, `src/boards/esp32s3_50_rgb.hpp`; untested -
      Tom's checks under Tom). RGB panel (LovyanGFX Bus_RGB, 13 MHz, frame
      buffer in PSRAM) with the 320x240 layout at 2x, centred (640x480,
      black bars); GT911 polled without INT; SD over SPI (FSPI); NS4168
      by I2S (`BOARD_AUDIO_I2S`); serial on UART0 (CH340C). QEMU:
      `qemus3_50` (2x copies checked: 0 bad pixels through Home, Settings,
      Rotate 180, Swap Red/Blue, Invert, Pool's Play). Facts:
      board_5inch_facts_2.md (scratch -> Project).
- [x] Secret J45's piece takes in the "Journal Entry 47" heading (the
      map overlaps it; a rectangle can't separate them). v0.201.0: a piece
      may leave out its bottom-right corner (Piece::cut_x / cut_y, in the
      paper's colour) - J45 cuts from 370, 215; checked by eye with
      tools/devkit/src/journal_dump.cpp on the GOG PDF.
- [x] Check: pdfview's State (FileSource cache, >4 KB) lands in PSRAM on
      the S3 - its card reads must go through the internal bounce.
      v0.196.21: it did (fs::File reads straight into the FileSource's
      cache inside the State); the FileSource now in internal memory
      (heap_caps_malloc MALLOC_CAP_INTERNAL). viewer.cpp's are static,
      on the stack or under 4 KB (internal) - fine.
- [x] (reviewed 2026-11-29: done but the first map - the party menu marks the chosen member in every game
      (draw_party_menu, CYD_MENU_HIGHLIGHT); the C5 sound v0.149.1; the introduction in two pictures (the
      table's full-width piece, then columns); the journal viewer's Column / Whole / Turn; Volume as one key
      v0.150.0. LEFT, below: Treasures' first map.)
      Tom's tests 2026-10-24 (12:14): Treasures' party menu shows no
      highlighted character (View then shows whom?); the C5's sound still
      distorted, harsh, like static (v0.145.1's fix didn't cure it); the
      Treasures introduction entry in two pictures - the full-width first
      paragraph, then the rest ("Dear Friends...") at one column's width;
      the journal viewer for ALL games: scans are whole facing pages - cut
      into columns (two a page), default one column wide, Whole for maps,
      no "Full Size", a 90-degree turn for map entries filling the screen;
      Treasures' first map illegible - clean it up (Tom: replace its text
      with readable font text - not allowed: the journal's text can't be
      shipped; cleaned-up picture / the Companion's own pictures instead);
      Settings' Volume as one key: tap left -, right +, 5% steps, the small
      "Volume" label, the percentage between - and +, a mute symbol at 0.
- [x] v0.235.0 Treasures' journal: its first map (entry 1, kMap) hard to read - Tom (2026-11-29): a cleaned-up
      picture. `kClean` / `journal::clean_map` (SPEC 7): 3x, the levels stretched, the shaded rooms flat; made by
      the scan from the player's PDF (revision 2: a Rescan remakes older journals). Checked: host test (a kClean
      piece 3x, the pieces after it in place; clean_map's print / paper / flat shading), journal_dump on Tom's GOG
      PDF (504 x 762, looked at). Not run in QEMU here (PlatformIO 6.2.0.post1 refuses the platform) - the scan's
      extra memory ~48 KB (the piece 42 KB + 5 KB) beside the decoder's.
- [x] v0.149.1 (Tom, 2026-10-24 12:41: C5 sound fixed in every playable
      game): the C5's Curse / Secret sounds were also distorted - the
      output (PDM up-sampling / quarter scale).
- [x] (done - Tom, 2026-11-29: built long ago) Tom (2026-10-24, 12:21; 12:34 Settings: one Game Sound key naming
      the mode, tap to change - Tandy / PC Speaker / Darkness / Gateway /
      Treasures by what's on the card; in those three games just the game;
      Volume -/+ wider, half-width Mute toggle - done v0.150.0; the game
      modes play Tandy until the recordings are wired). Tom's idea:
      the later games' better sounds on the early games - Claude's plan: a
      Game Sound choice "Recorded" that plays the player's own Pools of
      Darkness (or Treasures / Gateway) ZOUNDS.DAX samples for Curse, Pool,
      Secret and Champions' effects, when one of those games is on the card
      (effect numbers already mapped as Darkness's; the player's files read
      at run time, nothing shipped). Built (branch rec-sound): the three
      modes play the recordings (`Clips::lent`, recorded_sound_facts.md).
      Tom to listen: Curse / Pool / Secret / Champions in each mode - the
      step (Darkness's pad 0.2 s, Gateway's / Treasures' a 16 ms tick),
      hit, miss, sling (the arrow), magic hit (the stars' sound), death;
      the title and anything else stays Tandy.
- [x] (2026-11-29: done - all three Krynn games playable, their sound and music in) Krynn (survey 2026-10-24, the Project's claude/krynn_facts.md):
      Champions = Secret's engine (port started, branch champions); Death
      Knights = Darkness's engine at 4 bits (LOAD FILES / PIECES 3
      operands, a 216 + 220-byte record); Dark Queen = a new C program
      with HLIB .TLB / .GLB libraries, only the scripts (Darkness's ECL)
      shared - a near-new port. Dark Queen on classic boards: chosen
      2026-10-24 (above: the VGA files drawn in 16 colours through their
      own EGA tables). Also: the Krynn games' sound is an EA driver
      (SOUND.DAX / MIDI.DAX), not decoded yet.
- [x] Gateway to the Savage Frontier (done v0.227.0 - the behaviour pass below; the ending's (a) - (c) v0.227.1; v0.144.0, SPEC 6e): PLAYABLE (Play
      on) - matches DOSBox through Yartar, the wilderness, the vault, shops,
      fights; its GOG journal table (v0.142.0). behave gateway is light
      (creation 1084 cases, 48 menu states) - Claude: a deeper behaviour
      pass (spells, monsters, items, as Curse's sweeps). Music: its title
      song since v0.197.0; the
      wilderness start selects ARNOLD where the original has MERL - v0.227.0: the original's
      leftover pointer (DS 0x56A8, kept from before the load and put back by the wilderness step,
      GAME.OVR 0xD94 / 0x3F6C), pointing where the new party's records happen to lie - not followed
      (a 3D save loads with its first member selected in both, DOSBox). Behaviour pass v0.227.0
      (tools/devkit/game_pass.sh gateway): behave gateway 3/0, matrix 209/0, levels 14/0 (its oracle
      now: lv_oracle.py gateway), economy 13/0, features 26/0, rules4 47/0, fightfuzz seeds 1-3, campfuzz,
      navcheck, saveload, monkey - no rule breaks, no sanitizer reports.
- [x] Journal tables (v0.142.0): Secret 72 entries, Darkness 99 (its
      book has no entry 13), Gateway 62 - checked by eye; Darkness's
      mentions now offered at a key wait too. Small leftovers: neighbouring
      text at the edges of four maps (Secret 45, Darkness 36 / 38, Gateway
      7). Treasures' GOG PDF (72 dpi, several pictures a page): its table
      (84 entries) came with v0.171.0, the reader takes each page's
      pictures by index - checked again 2026-11-15 (journal_dump: entries
      1, 5, 20, 47, 82 whole).
- [x] Darkness's fight memory (v0.136.1): the 30-monster test fight 169
      -> 150.6 KB (Curse 146 -> 132, Pool 147 -> 133): the script's code
      parked during fights and its memory the fight's arena, the monster
      groups made as needed, the spell names packed, smaller fighters,
      Darkness's background picture freed. Only 3 KB spare: next cut the
      monster records (~540 bytes each, up to 48) - a group's copies
      sharing one, or growable effects (108 bytes each).
- [x] Darkness's sounds, with its fights (the burst: done before; v0.196.19
      the shots: the pointed types 12, every other shot - a sling's too -
      9, Darkness GAME.OVR 0x20E42, Treasures 0x28FDC the same): the area spells' burst plays
      effect 11 again as their picture shows (spells 0x22, 0x2F, 0x40,
      0x57, 0x5B, 0x73 - GAME.OVR 0x29D34 +0x1451; and an item's burst,
      +0x5FB8); a ranged attack's one sound: 12 for the item types 4, 5,
      7, 0x0C, 0x1E, 0x42, 0x4A, else 9 (+0x2800 of GAME.OVR 0x1E642 -
      check Darkness's shot kinds give that). darkness_sound_facts.md 4.
- [x] Tom (2026-10-23): yes - Darkness's race adjustments and the
      cleric's experience bonus from Wisdom 16 behind Game Fixes.
- [x] Tom (2026-10-23), Darkness's fights: Power Word Blind's worked-out
      time behind Game Fixes - yes; Energy Drain stays one level (no
      switch); Power Word Kill and Resurrection as AD&D behind Game Fixes;
      dragon fear ends with the fight behind Game Fixes. (Claude: the
      last three on branch darkness-leftovers.)
- [x] Tom (2026-10-23): the bulette's leap - the original's way (never
      happens) in the game, the working leap behind Game Fixes; the same
      answer for every future question of this kind (CLAUDE.md).
- [x] Darkness's sounds (Tom, 2026-10-23): Claude's recommendation -
      two choices, Tandy = the recordings as they are (the SL / TL DAC,
      the GOG Sound Blaster), and the PC speaker; no EX / TX chip choice
      (it differs only by a little grain). The game goes on while a
      sound plays (Tom OK, 2026-10-19).
- [x] (2026-11-27: Tom needn't - PoolRad's play-through walked Phlan's gateway, temples and the unsettled areas
      and fought with Aim / Manual on empty squares) Tom: v0.104.2 - Pool's walls round Phlan's gateway / the
      temples, and Center in a fight (Aim, Manual, an empty square).
- [x] Tom (2026-10-23): the switch is **Game Fixes** (was Game Fixes) -
      the originals' behaviour in the game, the engine's fixes behind it
      (v0.139.0).
- [x] Claude: Secret's Barkskin - the original runs Heal's routine for it
      (nearly full hit points, no effect). v0.196.17: with Game Fixes no
      healing, effect 0x0D for 4 + level rounds; 0x0D's own rule (+1 to a
      save not against magic - Secret / Darkness / Treasures, their
      handlers) in the engine for all three (behave secret: 5415 / 0).
      v0.196.18 the Dark Queen's too (DQK.EXE 0x4E0AD in its save event
      0xC - [0xB2E7] the save's d20, [0xBEBD] the kind); rules4
      ONLY=barkskin. v0.196.22 Death Knights' (its effect 0x30, handler
      GAME.OVR 0x1CB11 in events 0xB / 0xC): AC 1 better against blows
      and a save + 1 unless the spell cast is of class 4. PoolRad, Curse,
      Gateway, Champions have no Barkskin (no such spell / name).
- [x] (closed 2026-11-27: the Dev Tools are gone since v0.209.0) Tom: when you have a moment, Secret's Screen Test and Walk Test
      (Settings - Dev Tools on its page) on a board - the frame, title,
      credits and maps should look like the original's.
- [x] Tom (2026-11-06): Modify's menu line - its highlight never moved,
      Exit only by a tap. v0.173.2: Up / Down go round the items and the
      menu line (between the last item and the first); there Left / Right
      move the word and Select picks it; on an item Left / Right still
      change the value. Checked in the playsim (MODOPS) on Curse, Secret,
      Darkness: Exit reached and picked by the keys.
- [x] navcheck covers Modify (2026-11-07; rules M1-M5, NMODIFY - the
      monkey goes in from the Trainer's / a hall's party menu): all nine
      games, 0 failures after the fixes - Modify's word kept by the View
      under it came back on every redraw (Left / Right on the menu line
      did nothing once a word had been picked; `modify_menu_line`), the
      Dark Queen's party menu kept View's / Modify's words in hand (a tap
      on a button lit them), Pool's creation lists' Select a column left of
      the box, the Trainer's Keep forgets spells memorized past slots that
      a lower Wisdom / Intelligence took away (party check P5).
- [x] Rule-check gaps, round 4 (2026-11-07; `behave rules4`, facts:
      claude/rules_round4_facts.md): the turn table against each program's
      own bytes (found by content), each game's turn routine (Curse / Pool
      listing, Gateway / Champions GAME.OVR, Darkness R13) and who may turn;
      Restoration / training's lost levels (coab); Haste's ageing (coab);
      poison / disease over a rest (spell_facts / coab handlers); the Krynn
      moons' caster level and saves (Champions / Death Knights programs).
      Fixed: Champions' turning (13-column table at DS 0x444, its own rules,
      Majere + 2, turns by undead loaded), Gateway's paladins turning,
      Curse's former clerics turning (+ AI turn before spells; column 0 the
      original's, Game Fixes the level's), the moons' caster level
      (Champions, Death Knights) and Death Knights' moon saves.
- [x] Dark Queen: "Not in the engine yet." in the NMODIFY runs (2026-11-07,
      unversioned): the camp's Load (not the Trainer). DOSBox: "Game not
      saved. Load anyway? Yes No" unless saved in this camp, then the party
      gone and the party menu's "Load from where?"; the camp save asks "Exit
      to DOS?" - both done. Also its creation's Reroll menu Modify (the same
      Modify screen on the new character, Keep / Exit back - DOSBox), and
      every reachable "Not in the engine yet." in the nine games: PoolRad's
      camp Animate Dead / Blink and Death Knights' camp Blink (their fight
      handlers), the Dark Queen's 0x5F (Death Knights' scroll of
      protection); the rule tables' load failures say "Not enough memory."
- [x] Death Knights: "fighter 1's turn without Move (moves 0, rec move 6)"
      (2026-11-07): the check's blind spot, not the engine - the turn began
      while navcheck's probe settled and the next monkey action (its own
      Move) spent the 12 moves before the check looked (traced: round 3's
      menu with 12 moves, then Move to under 2). sweep.cpp checks a turn's
      start after the probe too; seed 2 replayed clean (same 2004 probes).
- [x] Rule-check gaps left from round 4 - closed 2026-11-15 (v0.203.1):
      each part below was done in rounds 6-22; the last two pieces now -
      Death Knights' death knights cast their one Fireball at 15th level
      (GAME.OVR 0x2EBA3 takes effect 0x4E away only AFTER the cast, and its
      caster routine 0x34EFB gives 0x2F 15 while 0x4E is on - the engine
      took it away first, so its fire15 never counted); [0xC447] (set while
      an item is used, 0x25A77) 6 for a non-item spell = the engine's
      power_of(item). Training's list shown: train_offers_spell (each
      original's training routine, cited there). Still open from it: Death
      Knights' Cure Disease routine (its "is not diseased." has no caller).
      Rule-check gaps left from round 4 (the history): items used outside fights for
      Pool / Darkness / Gateway / Treasures / Krynn (Curse and Secret have
      checks - 2026-11-08: done, below); spells offered at training (Curse's list stops at 5th level -
      later games' own code not read); dual-class beyond Curse's checks;
      the Dark Queen's moons (its C program not read); Death Knights' mage
      caster level takes the ranger's level unchanged (max, unsigned - not
      done); Haste's ageing and the rest's poison / disease in the later
      games checked against Curse's rules only (their code not read);
      Gateway's / Champions' AI turning (only Curse's / Pool's known); the
      turn routines of Death Knights / the Dark Queen assumed Darkness's.
      2026-11-07 (rules4 ONLY=caster, turn): DONE - the Krynn caster
      levels read (Champions GAME.OVR 0x38FA4, Death Knights 0x34DCA):
      both count the KNIGHT (class 7), not the paladin (6 for one with no
      cleric / mage, knight < 9, ranger < 8); Champions a cleric's spells
      max(cleric, knight - 8) skill levels; Death Knights max(cleric,
      knight) and a mage's max(mage + moon, ranger) - levels, unsigned
      (fixed; 20 cases). Found with it: Champions' spell codes are Death
      Knights' (0 cleric, 1 druid, 2 knights' specials, 3 magic-user, 4
      items - checked in START's table and its caster routine); the engine
      read 3 as the items' code - its mages' spells cast at 12th level and
      weren't usable (memorize / learn / slots); now mapped as Death
      Knights'. Death Knights' turn routine (GAME.OVR 0x1FEAA) read: =
      Darkness's with Majere's clerics (record 0x23 = 2) 2 levels higher
      (fixed, turn_rule 3; 176 cases). Gateway's caster level = Curse's
      (0x418C8, read). Left: Gateway's / Champions' / Darkness's AI turning
      (their AI routines reach the turn routine through overlay stubs -
      not traced; the engine's computer never turns there); Darkness's
      turn takes the skill level (its call 0x102:0x48), the engine the
      level (former clerics only); Death Knights' Turn menu condition and
      spell 0x2F's 15th level / the [0xC447] 6th-level case of its caster
      routine; the Dark Queen's turn and caster routines; Darkness's /
      Treasures' caster levels; training spells, items outside fights,
      dual-class, Haste / rest in the later games - not reached.
      Done 2026-11-15 (v0.200.3): Haste's "ages once" mark is 0x20 in
      Darkness, Treasures and the Dark Queen (GAME.OVR 0x1B89D, 0x21423;
      DQK.EXE 0x4E574; 0x10 elsewhere), Champions says "ages"; poison
      over a rest / in fights: Secret, Darkness and Treasures' damage
      effect renews 0x1A (the dwarves' effect) instead of itself - one
      point, then none (GAME.OVR 0x112AE / 0x1AE7B / 0x2096F) - kept,
      AD&D's behind Game Fixes (SPEC 12); Death Knights has no Cause
      Disease course (its 0x22 is Dispel Evil's effect, 0x2B / 0x2C have
      empty handlers). rules4 rest checks the original's poison; all nine
      games rules4 clean (PoolRad 48, Curse 50, Secret 48, Darkness 54,
      Champions 59, Knights 61, Queen 93, Gateway 47, Treasures 58).
      Dual-class (behave classes ONLY=dual on Secret, Darkness, Gateway,
      Treasures): all pass but Darkness / Treasures' "saves the new
      class's only" - Curse's rule; theirs count the former level
      (0x38C8A, classes.cpp), as built. Open: Death Knights' Cure Disease
      routine not found (its "is not diseased." is never referenced) -
      its cure list kept.
      2026-11-08 (rules4 ONLY=learn, every game but the Dark Queen): the
      training's new-spell list read in each original (its spell-list
      mode 4): PoolRad 1-56 with slots, not known (no can-learn check);
      Curse / Gateway 1-100, slots, can learn, not known (the engine's);
      Secret the magic-user's lists (DS 0x5851, levels 1-7, 11 a level -
      its 1st-level 11 / 18 / 21 never offered); Darkness / Treasures
      1-126, magic-user spells only; Champions / Death Knights the robe's
      lists (DS 0x4208 / 0x8189, White list 2 else 3, levels 1-4 / 1-8).
      The engine offered cleric / druid spells (Secret, Darkness, Krynn)
      and every robe's spells (Krynn): fixed (magic::learnable,
      Layout::mu_lists); 600 random set-ups a game, 0 differ (the old
      code: 121-573 differ). PoolRad's spell 56 (cleric 7th level:
      its record's 0xB8 read as the slot count) modelled since (magic.cpp
      learnable; Game Fixes: none - seen 2026-11-14). Left: when the
      list is shown (the originals' training condition) not compared.
      2026-11-08 (rules4 ONLY=use, every game but the Dark Queen): items
      used outside fights - each original's UseMagicItem read (PoolRad
      GAME.OVR 0x22AC5, Gateway 0x2FC02, Darkness 0x2569C, Treasures
      0x2E0EF, Champions 0x29242, Death Knights 0x25A77): the same "used"
      test (not a scroll, 0x3D, 0x3E < 0x80), Must be Readied, the
      combat-only question and the use taken (count, then charges) as
      Curse's. The scroll's reader differs: PoolRad no test at all,
      Darkness / Treasures by skill levels (a paladin / ranger past 8th
      reads); the engine used Curse's rule everywhere and rolled the d100
      for everyone (a die the originals roll only for a thief past 9th):
      fixed (magic::scroll_reader). Treasures' own items with 0x3E
      0x0F ("jumps" - fights), 0x10 and 0x11 ("is already affected" - an
      effect on the user) have routines of their own (GAME.OVR 0x2DBF3 /
      0x2DD75 / 0x2DB44) - done since (play.cpp tr_own_item /
      tr_effect_item / tr_map_item / tr_fight_item; seen 2026-11-14).
      2026-11-08 (rules4 ONLY=canuse): the Krynn games' can-learn read
      (Champions GAME.OVR 0x2DC8E, Death Knights 0x29C84): cleric spells
      for a cleric or a knight past 5th (Death Knights also a paladin past
      8th, Champions none), druid spells for a ranger past 6th (Death
      Knights 7th) - the engine had Curse's (paladins past 8th, no
      knights): fixed in magic::can_use, 800 set-ups a game. Death
      Knights' Turn menu condition read (0x94CC: cleric, or paladin past
      2nd, turns < the undead loaded) = Darkness's, the engine's: no
      change. AI turning: Gateway's computer (GAME.OVR 0xD266, reached
      from its AI at 0xD14A, before its spells: not turned yet, a cleric's
      skill level - no paladins - and an undead check 0x97:0x52, then the
      turn stub 0x97:0x4D the menu's Turn calls) and Champions' (0xC772,
      from 0xC6D3, before its spells: the menu's test - turns < the undead
      loaded, a cleric or a former one) now turn as Curse's computer does;
      fightfuzz seed 1 x 40 fights each: no rule broken. Darkness's AI
      turning: done since (its AI 0x9C61 calls 0x9D14 - after the item
      and the pending spell, before a new spell: combat part 0x13 = 0, turns
      under the undead loaded, cleric skill > 0 or paladin skill > 2, the
      target finder 0xA1:0x48 - play_fight ai_turns' dk_ai; seen
      2026-11-14); Champions' AI compares the old cleric level with record
      0xD7 (the engine: the menu's test); the undead check (0x97:0x52 /
      0x88:0x52) taken as Curse's (an enemy undead in range).
      Round 6, v0.178.0 (facts: scratch /tmp/claude-0/ag/round6_facts.md):
      [x] the Dark Queen's can-learn (DQK ovl 0xA 0x5A311: cleric spells
      and the gods' specials - Wisdom, a cleric, a knight past 5th or a
      paladin past 8th; druid spells a ranger past 7th; magic-user
      spells a magic-user or a ranger past 8th) and caster levels (res
      0xB4E0: max(cleric, knight), ranger - 7, max(magic-user + the
      robe's moon, ranger - 8), items' 12) - rules4 canuse 3200 / caster
      15000 cases; its training list (mode 5, 0x5AFD9) checked = the
      engine's (learn, 600 set-ups); its moons now reach magic::moon
      (q_moons / krynn_moons). [x] Death Knights' can-learn: magic-user
      spells need a magic-user or a ranger past 8th (0x29D16). [x] the
      Dark Queen's fight words: its boxed print 0xCD31 (from 0xB14E: the
      name, the words a row below, 23-38 x to 21; a word whose space is
      just past the box goes without it) - rules4 wrap, 3000 strings
      letter by letter; its weapon line the same way (res 0xA50B, rows
      7-9). [x] Treasures' own items (0x2E15B): 0x11 an
      effect on the user (Potion of Spell Enhancing: 0x9F, 1d4 x 10 + 40,
      "Is empowered", + 3 caster levels - 0x40DEF; already affected:
      nothing used), 0x10 the maps (GEO block 0x3D shown, nothing used),
      0x0F nothing outside fights - rules4 use (84 checks). [x] turning:
      Darkness / Treasures by skill levels (0x392EE), their computer
      turns (0x9D14 / 0xAB2C, not while fleeing) and Death Knights'
      (0xA46C); Champions' computer by its own test (0xC772: old cleric
      over 0xD7); Gateway's finder types 1-12 (0x17679). [x] PoolRad's
      spell 56 at training (0xB8, kept; none with the Game Fixes).
- [x] Round 7 (v0.179.0; facts: scratch round7_facts.md, to go to the
      Project): Treasures' boots' jump in fights (0x2DBF3: spell 0x7F's aim,
      "cannot go there" only when someone stands there - a wall too, kept;
      Game Fixes: Dimension Door's squares; 0x9C off "is free to move",
      "jumps"; a charge and the turn either way) and the maps in fights
      (shown, nothing used, the turn goes on) - rules4 use, 7 cases. The
      Dark Queen's moons: its clock steps them a day at a time (DQK.EXE
      0x5D6E: counters 0x1FD-0x1FF, limits 8 1 6, phases 0x1FA-0x1FC - the
      engine read game byte 0 for them: always new), a new game's at 2, a
      fight's mages carry their robes (saves 0x8576, caster level 0xB5E6),
      the moon's extra spells over levels 1-9 (0x4501C) - rules4 moons 906
      + 72. The computer's items: Darkness's / Treasures' item routine is
      an empty body (GAME.OVR 0x9D9A / 0xABB4) - never; Death Knights'
      (0xA4D3) before the pending spell, Turn, spells - rules4 use, 8 games.
      The armoured human magic-user in a fight (the can-learn's fight
      clause: Secret 0x2C76B, Darkness 0x29DED, Treasures 0x32CCE, Death
      Knights 0x29D23, the Dark Queen 0x5A402; a ranger past 8th may) -
      rules4 canuse.
- [x] Round 8 (2026-11-09, facts: the Project's claude/rules_round8_facts.md):
      Death Knights' computer item routine (GAME.OVR 0xA4D3) rolls its d7
      rounds and walks the items but its chosen-item pointer is only ever 0 -
      it never uses one (as Darkness's / Treasures'; the Dark Queen's
      DQK.EXE 0x2E105 is an empty body too); in those four games the
      computer's pending spell goes off after its morale test and items
      (the turn routine sends computer fighters straight to the AI: Death
      Knights 0x9384, the AI's order +0x1260 morale, +0x2B8 items, +0x141
      pending) - rules4 aiorder / use. The Dark Queen's Turn Undead found:
      0x25E77 (menu 0x22DC7, computer 0x2E078 - not fleeing, turns under
      the undead loaded [0xC2ED], the class test; finder 0x260BE: highest
      type up to the limit, the limit made that type): plain levels
      (0xBE14), Majere's + 2 (record word 0x19B = 2 - the engine's f.god
      was Champions / Death Knights only), game byte 0x0F less - rules4 turn
      66 cases, former, aiturn. Its fight pages: the fall after a hit
      (0x25020) / a damage text (res 0x8F04) goes on at the row after the
      words (it started at row 10 here), "Goes Down" (0x19B) and "%s and is
      Dying" (0x1A5) for the damage text's (here "goes down" / "and is
      Dying"); the box's page-full wait (0xCEEA) - FSt::More; the weapon
      name's trailing space (0x9FDC) - rules4 qpages, wrap (448 full boxes
      against a model of 0xCD31). The moon's extras: any level, slots or
      none (0x45519; list mode 1 0x5AF2D has no level test) - rules4 moons.
      Champions: its computer's finder limit (0xC772 [bp-6]) holds the AI's
      last dice call's side count (the dice routine's pushed argument at
      that stack place: 4, 2 after a d8 of 8) - types 1-4 here; its
      can-learn has the fight clause (0x2DD6B) - rules4 aiturn, canuse.
      Training's spell list: Champions (0x25666) a magic-user's new level
      or any training of a ranger past 8th (as here); Death Knights
      (0x199DE, ovl 0x61 +0x49DE) a ranger's own new level past 8th, as the
      Dark Queen (here: any training) - fixed; rules4 trainspell. Both
      skip it while creation levels a new character ([0x4B58] / [0x8C5C]).
- [x] Round 8 left (done 2026-11-09, round 9 - facts in the Project's
      claude/rules_round9_facts.md): training's spell list read in every DAX
      game (GAME.OVR: Curse 0x25534, Secret 0x22837, Gateway 0x2BEFC,
      Darkness 0x18DF6, Treasures 0x1E6E7 - a magic-user's new level or
      any training of a ranger past 8th, as here; PoolRad 0x1C8DE: a
      magic-user's new level only - fixed; rules4 trainspell on all
      nine). The Dark Queen: "lost a spell" now at the hurt (row 12, its
      wait clearing the box; after a blow 0x2522F the fall at the blow's
      end, after a damage text 0x9106 below it; the spell marked spent,
      nothing at the turn); "reflects it!" at 12 under the gaze, "engulfs
      %s" / "constricts %s" at 12 on a blank box (their words were missing
      from its table - added); an undead's fall (record 0xC8 & 8) "goes
      down" / "Goes Down" only; the full box's key is the prompt box
      "Press [Return] to continue." (res 0xD400 -> 0xE645, its arguments
      unused) - rules4 qlost (6 checks). Death Knights' / the Dark Queen's
      bandaging: in the move-and-attack step after morale, items, the
      pending spell, Turn, spells (GAME.OVR 0xAEE7 +0x3C - 0x151D was the
      weapon choice; DQK.EXE 0x2E94D) - fixed; rules4 bandorder. Death
      Knights' fuzz "boot": the save's own opening fight lost while booting
      (the dice) - the fuzzer passes it over. Champions' d8-of-8 limit 2:
      still open (below).
- [x] Round 9 left (done 2026-11-09, round 10 - facts: scratch
      round10_facts.md, for the Project's claude/rules_round10_facts.md):
      Champions' coin 0 (record 0xEB, Silver, worth 1 - DS 0x0F46) now the
      engine's money place 2 (electrum's): worth (GAME.OVR 0x2A18F) and
      payment (0x2BA47) count / zero it, pooling (0x2BE03), sharing
      (0x2BF2C, 6 down to 0, weighed as given - 0xB945), a fight's coins
      (0x63D4) and the NPCs' share (0x798E) move it; the weight's
      recalculation (0x37484) and View (0x273D2) leave it out (coins 1-6).
      The counter's coin list (0x2C61C) is the record's order up from
      coin 0; View's Trade / Drop (0x29D75) jewelry down to copper - both
      were the engine's 6-0 order (platinum before steel). Its scripts'
      coin codes 0xBB-0xC3 are the record's 0xEB-0xF3 (0x9330 / 0x96AD) -
      they read copper / bronze / steel / platinum one place off before.
      Death Knights' coins: steel 0x3F, gems 0x41, jewelry 0x43 only (no
      indexed coin code in its GAME.OVR); the Dark Queen's 0x4C-0x50, its
      weight 0xA971 three - as the engine. economy L1 / K1 (2100), W1 / I1
      from the record and DS 0x0F46. Appraise: Death Knights' (GAME.OVR
      0x295A7 / 0x297FD) Champions' halved values - it had Curse's whole;
      the Dark Queen's (DQK.EXE case tables 0x49D87 / 0x4A03C) the same
      but its 41-50 jewel 250 + random(1500); oracles/appraise.py, economy
      G2 (300 a game). The Dark Queen: Feeblemind says "loses intellect"
      (it said nothing) and loses the spell under way at once ("lost a
      spell" at 12 - 0x53EDE / 0x53F17); one coughing in a stinking cloud
      (its save made) loses it too (0x816B; nausea not) - rules4 qlost 7 /
      8. Champions' computer: combat byte 0x15's dice at each turn's start
      (0xC5B0-0xC614) kept per fighter, the last die's sides its Turn
      Undead limit (2 after a d8 of 8) - rules4 aiturn (3584 dice cases,
      the limit 2). Queen fightfuzz seed 13 fight 26: not a stall - the
      last member's bow hits the AC -10 white heads only on a 20 and wins
      near round 150; R10 now reports only fights whose hit points stand
      still 60 rounds past FIGHTCAP (or past 4 x FIGHTCAP).
- [x] Save / load round trips, every game (2026-11-09, v0.182.1): sweep
      saveload 0 problems on all nine. Found: the check planted Curse's
      script places (0x4C05 / 0x7E10) in Darkness-type games, which don't
      have them (their script memory is the 1 KB game block at 1-0x400) -
      now 0x3F0 / 0x3F8 there; the Dark Queen's loaded effects kept the
      original's next-effect pointers (bytes 5-8) while its save writes the
      engine's marks - now cleared on load, as an effect the engine makes;
      the bytes a camp's own script changes (the check saves from camp, a
      load runs the area's start again) are left out; PoolRad's wall-set
      words 0x4CFA-0x4CFF (written at each save for the original's load,
      not read back by the engine's) excepted. The check prints the values.
- [x] Round 10 left, done in round 11 (2026-11-09; facts: the Project's
      claude/rules_round11_facts.md): the to-hit roll found in every
      program by its shape (tools/devkit/tools/tohit.py; DQK.EXE 0x8461,
      called from the blow 0x26407): d20 1 a miss, 20 counted 100 (always
      a hit), 17+ the high-roll flag - the engine's already; the side's
      bonus was missing in Darkness, Treasures and the Dark Queen (their
      game block's 0x2F / 0x01, the engine read Curse's 0x7F71 / 0x7F70 -
      nothing there) and every difficulty adjustment: Darkness-type and the
      Dark Queen 1 +2, 2 +1, 4 -1, 5 -2 (byte 0x27), Gateway 0 +2 ... 4 -2
      (word 0x4CF4). Secret / Death Knights / Champions compare a constant
      (0x1F4) - none (Secret's and Death Knights' given by Game Fixes, SPEC
      12). play::side_bonuses; rules4 tohit against oracles/tohit.py (the
      switch walked for every value) - 9 games, 0 wrong. The Dark Queen's
      coughing: 1d4 + 1 minutes (a minute a round), data 0xFF, as nausea;
      nothing for the undead, the nauseous, effect 0x8F, flags 2 & 0x18
      (DQK.EXE 0x805D) - rules4 qlost 8 / 9. Its Feeblemind (spell handler
      0x58108): effect 0x44 kept (no time), Int / Wis in use 3 at once, the
      spells being memorized forgotten - rules4 qlost 7. Champions' byte
      0x15: every reader found - its step rows (DS 0x396 by mood, 0xCC6A /
      0xCF53; the flee's d2 is its mood, the way the party's facing as
      PoolRad's; a step back: the next row, then the target dropped, then
      no more moving) - rules4 aimood (240 cases + the step back); its AI
      order as Death Knights' (the pending spell after morale and items,
      0xC699; bandaging in the move step 0xD270) - rules4 aiorder /
      bandorder now on Champions. The Dark Queen's saveload: 0 problems
      since v0.182.1.
- [x] Round 11 left (round 15, 2026-11-10): the step rows by mood in every
      DAX game (rows PoolRad DS 0x2AE, Curse 0x2B8, Secret 0x32C, Gateway
      0x390, Darkness 0x8E8, Treasures 0x8F4, Champions 0x396, Death Knights
      0x312; the same AI dice in each), the flee's way from the party's
      facing (+1 in Darkness / Treasures / Death Knights), the try's cost
      test (strict; PoolRad's own) and its cloud squares (effects, driven,
      flags 2, 7+ HD, a save - per game), the second step back's new target
      (none: it guards) - tools/devkit/oracles/aistep.py, rules4 aimood on
      all eight. Feeblemind: Darkness / Treasures as the Dark Queen's (their
      generic save rule, not Secret's; 3 kept by the recalculation), Death
      Knights' drain-2 as the original behind Game Fixes - rules4 feeble.
      The Dark Queen's DAMAGE (0x4256F): its saves' branches, bonus & 0x0F
      (swapped branch behind Game Fixes); its one-target roll 0x83D0 already
      as the engine's (natural 1 misses, 20 = 100, roll + bonus > AC).
- [x] Round 15 left (round 16, 2026-11-10): the Dark Queen's to-hit hooks -
      its handlers are DS 0xBEE8 + 4 x effect (dispatcher 0x53775; overlay
      w9, segment 0x2B3A at file 0x4DE90, a second segment 0x30CC), filled
      at 0x52E42-0x5362x: event 0xA / 0x10 / 0xB read and matched (hooked
      roll under 0 a miss; giants -4 always; no gnome +1; Invisible to
      Animals on the holder's own flags; no bite for 0x45; unnamed +2 / -2
      / -1; Shield front only, lost to coughing; coughing / blind / dance /
      highlight / iron skin AC; the dragons' fear 0x64 without a save);
      DAMAGE's one-target roll with the target's hooks; its clock steps
      each round's START (0x2336C -> 0x61AD -> 0x5EFF). Darkness's /
      Treasures' recalculation is Secret's (stat_fx all six; 18/xx for
      current fighter levels only). The count-2 finder followed (pass 2
      without the sight test; Darkness / Treasures scan from a random
      place) in all eight DAX games. Death Knights: the party's own
      feebleminded drains whoever it hits, as the engine did - but only a
      damaging blow runs the on-hit specials. rules4 qhooks / statfx /
      finder / khit; oracles qhooks.py statfx.py finder.py knights_hit.py.
- [x] Round 16 left (round 17, 2026-11-10): the Dark Queen's effect 0x83
      (0x543D8: the to-hit in use from record 0x87 + Strength's to-hit next
      to the target / Dexterity's missile bonus further off; its damage
      words lost - the blow works them out after the roll); event 0xA / 0x10
      side-effects (0x19's [0xAE66] a dead store - only the seen test
      0x25D90 reads it, zeroed before; the blind (-4) / 0xA2 (+2)
      attacker's own stored AC until a blow on it recalculates it); DAMAGE's
      cloak made fresh on a roll of exactly 0 before any fight (and its
      0xCF -1); every other game's on-hit after a blow of no damage (Secret,
      Darkness, Treasures, Champions, the Dark Queen need damage - the Queen
      not for a 0xB8 holder; PoolRad, Curse, Gateway don't); the computer's
      target at its turn as each DAX original's finder (rules4 turnfind,
      onhit, qhooks).
- [x] Round 17 left (round 18, 2026-11-10): at moves 0 the computer
      guards in all nine (each AI loop's moves test - Curse GAME.OVR
      0xBC50 ..., DQK.EXE 0x2E043), and the guard routine's tests (Curse
      0xCC32 ..., DQK.EXE 0x2EDFC: held, a readied weapon of range over 1,
      no moves - the turn just ends, no guard); the Dark Queen's finder
      (0x28AFE: tries = the list, a roll first, its taunted 0x8C - not
      0x5B, the lightning breath - moved to the list's front, taken free
      only from a list of 20; the turn's first 0x2DE27 and its AI dice);
      0x83's damage behind Game Fixes (SPEC 12); 0xB8 is carried by the
      Gas Spore (MONCHA.GLB 6) alone, 0x83 by item type 67 (Dawnshine's,
      ITEM.DAT 45 / 214 / 215). rules4 guard0, qhooks; oracles guard.py,
      carriers.py, qhooks.py.
- [x] Round 20 (2026-11-10, v0.195.0; facts: the Project's
      claude/rules_round20_facts.md): the computer's spell choice and
      targets from each original's code - the d7 games' judge (Curse
      GAME.OVR 0xBDEC: heal fall-through, every candidate's area by row
      byte 15, PoolRad's friends, byte 8 = 1, place 0, being-memorized
      places), the by-priority games' chooser and use tests (Darkness
      0x9DAD / 0x2249A, Treasures 0x2A74B, Death Knights 0xA787 / 0x22CE4,
      DQK.EXE 0x2F92E / 0x2902C), the finder at the spell's reach,
      "Spell Aborted" with no target; Secret / Gateway / Champions now
      follow row byte 14 as Curse / PoolRad did. Checks: rules4 aicast
      (the four games' use tests against their routines run in Unicorn -
      tools/devkit/oracles/aicast.py, emu16.py - 18-22 k states each,
      their spell rows, the chooser; the d7 games' judge), verify20.sh.
      The items' chooser (round 8) re-read: Curse's 0xBEE5 as the engine's.
      Round 19 left closed: the step routine's "moves / 2" is combat +6
      (the moves in half squares) / 2 > 0 = the engine's f.moves >= 2 -
      the same; the Dark Queen's morale figure now kept across fights.
- [x] Round 20 left (2026-11-10): the by-priority games' area finder -
      DONE v0.196.50 (round 23): Darkness GAME.OVR 0x22976 = Treasures
      0x2AC37 (a 37 x 37 byte grid, the use test summed over each
      fighter's area by its rows' half-widths DS 0xA9E / 0xBD6, two spell
      sets {34, 101} / {34, 91} - the window's low side / a quarter shape,
      the reach capped at 18 round the caster's target, the best over 0,
      a tie 25%, in the field and in sight); Death Knights 0x23207 (a half
      of 9, no sets, DS 0x648, its fireballs 0x2F / 0x6C); the Dark Queen
      DQK.EXE 0x2960A (word sums, a word table DS 0x5A40, one set {0x22,
      0x65}, under water Ice Storm radius 3 / Lightning 2) - each RUN in
      Unicorn (oracles/areafind.py, 3000 random fields a game) and
      `combat::ai_area_centre` 0 differ in all four (rules4 aicast); a
      spell with a casting time keeps its square (v0.196.51). The Dark Queen's
      spells 138-140 (class 4, 8th level rows past the engine's 138) -
      read (round 22): their name pointers (DS 0x25CB) are null, the last
      named is 137 - no spells there; the computer's weapon choice
      per game - DONE round 21 (v0.196.8): each DAX game's rating routine
      RUN in Unicorn (oracles/wrate_emu.py, 3000 random items a game;
      rules4 ONLY=wrate: 0 differ in all eight, the bare rating 414-1123)
      - holy water 8 against undead (PoolRad / Curse / Gateway 0x55,
      Champions / Knights 0x36), the lightning item of another alignment
      and the paralysing gaze 0, byte sums, Secret's hands rule (>= 3),
      Darkness / Treasures' target (the plus it needs, halving by blow);
      the choosers read (oracles/wrating.py: the same decision in all
      eight). Gateway's +0x3EE = script word 0x4CF7 = UNDER WATER (SAVE 1
      before ECL2's fights 2 / 82; "The water clears a little" 0x12987) -
      v0.196.13 (b.gw_water, rules4 ONLY=gwater): its chooser no missile
      weapon (0xEB39), nothing shoots (0x42318), Fireball / the item
      fireball "Nothing Happens." (0x385FB); v0.196.14 colour 8 blue in
      its fights (0x49714 / 0x49769: EGA 1, VGA 0,0,0x29 - fight_colours
      3); v0.196.15 a cloud gone "The water clears a little..." (0x129B6);
      v0.196.16 no tables and chairs (0xF852 skips the rooms' furniture
      0xEF50 - the engine's draw_block step 5); the Dark
      Queen's rating (DQK.EXE 0x2F081, chooser 0x2F1A6) RUN too (3000
      items, 0 differ; the bare rating 1137): Darkness's target rules, no
      item effect tests, the plus unsigned, Secret's hands rule, and a
      weapon with a range 0 while game byte 0x3C - UNDERWATER - is set.
- [x] The Dark Queen's draconians dying (v0.196.23-25) - NOT in the engine before (found round
      22, 2026-11-13; Champions' are: mon.explode / stone_death /
      acid_pool). DQK.EXE's own (qhooks.py handler map; carriers.py):
      Enchanted Baaz (MONCHA 87) 0xBB "loses his weapon" (handler
      0x51DE8; 0x99 the same word, 0x507D9 - no carrier); Enchanted Kapak
      (88) 0x9C "dissolves into acid!" (0x50BC8, read: its own square and
      each of the 8 round it on a d2 of 1, inside the field and on a ground
      of move cost 1 (DS 0x6197 byte 0), get ground 0x46 for 1d6 rounds -
      a cloud record on DS 0xB3D4's list, 0x50A0E; ground 0x46 is one of
      its cloud grounds with 0x1B / 0x1C / 0x1D / 0x1E - the square reader
      0x2AFE0 flags it; its harm not read yet); Bozak (78) 0x9A (queued
      on death - below) and 0xA6 given by code (0x50D62 /
      0x50F81), handler 0x5100F "explodes!" / "is stunned"; Gas Spore 0xB6
      (0x51A6A "explodes." / "dies from"). v0.196.23: the Enchanted Baaz
      (mon.stone_death 0xBB; its extra tests - the last blow's damage a
      multiple of 3, the weapon not cursed). v0.196.24: the Enchanted
      Kapak's acid (mon.acid_pool 0x9C, Facts::acid_ground 0x46 /
      acid_spread: lay_acid_spread; 1d6 no save, kind 0x100 - the cloud
      harm routine 0x7F9B's flag, 0x83A2; the AI's try - StepCloud kind 4,
      under 7 Hit Dice and not driven no step; "The acid drains" DS
      0x1E1; kGroundValues 0x47) - rules4 ONLY=qacid. v0.196.25 the
      Bozak (mon.explode 0x9A, Facts::bozak_1d6): queued as it dies, then
      after the blow / spell (0x48F:0x2AB8 = 0x97A8) "explodes." (DS
      0x208), 1d6 to each within a square (not those exploding too), no
      save, no stun - rules4 ONLY=qbozak. Not this monster: 0xA0 "rises in
      a new form" (given at 0x5074C - the dragon's?) and 0xA5 / 0xA6 /
      0xA7 (the Chromatic Dragon, MONCHA 74) - a later check. The Bozak's 0x9A (0x509AE,
      death event 0xD): not active (+0x18B 0) -> status word +0x64 = 10, put
      on a list (DS 0xC284, count [0xBD4C], up to 20), 0x9A taken off; the
      list's routine 0x50CF0: status word cleared, active again, a save
      (0x48F:0x26C1 with "rises in a new form" DS 0x846D) - failed: gets
      0xA5, 0xD2, 0xA6 (3), 0xA7, loses 0xA0 0x97 0xA1-0xA3; then 0x50DF0
      "immolates" (DS 0x8481) round it ... (not read further; "explodes!" /
      "is stunned" in 0xA6's handler 0x5100F). Death event 0xD lists 0x9A 0x99
      0x9C; 0xE 0x46; 0xF 0x44; 5 0x43. To port: read each handler's
      dice / saves / durations, then map onto the Champions machinery
      (bozak_burst, baaz_weapon, lay_acid) or Queen-specific variants.
      v0.196.26 the Aurak (MONCHA 77 / 91; QueenFx mad ...; corrects the
      reading above - events 0xD / 0xE hold 0x98 0xA0, 0xF 0xA1 0xA7, 5 /
      6 / 9 0xA5): its death (0x5070D) - up in its square with 20, "goes
      mad!", 0xA0 0xA1 0xA2 for ever, 0xA3 6 rounds with the call flag;
      0xA1 at its turn's start "immolates", 1d6 fire, no save, each foe
      within a square; 0xA3 run out (0x50F52): 0xA5 (blows' and spells'
      damage 0), 0xA6 3 rounds called, 0xD5 (the computer's turn ends -
      0x2DE46); killed again (0x50CF0): "rises in a new form", 0xA5, 0xA7
      (the turn's start: the first foe in the scan "gets zapped!", 2d6 /
      8d8 with 0xBF, the turn over - 0x1D99:0xEE1 = 0x247E1), 0xA6 for 3
      (its 0xA3 taken off with the flag runs 0x50F52: the 0xA6 called);
      0xA6 run out called (0x5100F): gone, "explodes!", 3d6 / 16d8 each
      within a square, no save, then a save vs spells or "is stunned"
      (0x35 for ever) unless holding 0x98 0xA0 0xA6 0x35. The remove
      routine 0x48F:0x17D calls a handler only for an effect given with
      the flag; 0x19C2 appends (no replace). rules4 ONLY=qaurak. The
      Chromatic Dragon's body (MONCHA 83: 0xA5 0xD2 0xD5 innate) is now
      unharmable and idle as the original's (fight_check R10 skips a side
      that can't be harmed). Not followed: 0xD5's other readers (the
      icon's facing 2; the free-attack list 0x259F0 with 0xD2); 0xA2's
      record 0x18E / 0x18F + 2.
- [x] The Dark Queen's monsters' own effects (round 22, carriers.py + the
      qhooks handler map; events 2 / 3 on-hit by attack, 4 the attacker's
      damage, 5 a blow's damage taken, 6 a spell's, 8 the set-up, 9 a spell
      effect given, 0xD death, 0xE the move step, 0xF turn start, 0x12 /
      0x13): v0.196.27 the mummy (MONCHA 38: 0xA8 magic fire + a die - 0x5145A,
      0xA9 a magic weapon half - 0x51478, 0xAA the rot - 0x514B0: not with
      0x32 or 0xD7, data d6 << 5 + 0x1F, the month clock 0x5163A "Rots..." /
      "Dies rots away" via rules::rot_clock shift 5, 0xAB the set-up fear -
      0x5156B: save +2 human +1 for a side of 6 or more, 1d4 rounds of 0x34,
      "is Unaffected" when made, 0x9E holders immune) and the zombie (37:
      0x9E immune to 0x34 - 0x50CE3; 0x9F a marker). v0.196.28 the Black
      Pudding 0xBA (0x51CC6, event 4: each worn armour of the target's - type
      row byte 0 = 2 - a plus less, "is Disolving %s's armor!", or at its
      floor (0, -1 for types 0x23 0x24 0x26) "Dissolves %s's armor!" and
      gone; any such armour: the blow's damage 0 - party members' armour
      only: a monster's items are its group's in the engine). v0.196.29 the
      Gas Spore (0xB6 at death unless spent 0xC2: "explodes.", 6d6 to each
      within 2, a save of type 2 for half - 0x2214's third argument 2 -
      0xB7 holders none, the spore dead; 0xB8 on any hit, its list's other
      specials first: the one hit unless 0x4C gets 0xB9 for a day - its end
      "dies from disease", rules::death_clock - "is Diseased", the spore
      spent and dead), the Enchanted Bozak 0xBC / Sivak 0xBD (queued at
      death, then "explodes" and spell 0x57 Ice Storm / 0x7C Meteor Swarm
      cast by the fallen one at all within its row's aim & 7 - 2 / 0: the
      Sivak's reaches only its own square, nobody). Cure Disease and 0xB9:
      not read. v0.196.30 the shambling mound (39: 0xAD electricity + 8 as
      absorb_elec - 0x516D2; 0xAE fire / cold half, none on a save against
      spells from a spell that can be saved - 0x516FC; 0xAF blows half -
      0x51754; 0xB0 engulfs on both hits unless 0x96 - 0x51765: 0xB2 held,
      0xB1 suffocating 2d4 turns - 0x518AF, the mound 0xB3; its turn a blow
      at the one inside, the turn over - 0x518DD; the engine's Curse-type
      engulf / holding machinery; the original's special blow dice - record
      0x190-0x194 - not followed). v0.196.31 its breaths (the breath
      handler 0x54A51 is Darkness's: 0x53 the big fire 24d10 + 12, 0x54
      fire, 0x55 cold - the white heads, 0x60 acid of kind 0x20; its own
      0xB4 the Death Dragon's death - a line of 8, kind 0x60 - and 0xCA
      Baldric's: one in 2 paralysis - 10 rounds, a save against breath,
      "is Unaffected" - its shape 4 of 5 made 3 lines - else cold; none
      with its own side on the path, as Secret's; "breathes %s" with the
      kind - the Queen's breath words were empty before), the troll /
      anemone 0xB5 (a hit point at each round's start and each turn's
      start - events 0x13 / 0x12 - while monsters stand, "is fully /
      partially healed"). v0.196.34: the rot's clock 0xD7 - nothing that
      heals with the heal routine's flag 0 (cure spells, rest, the temple -
      0x48F:0x25F7) heals its holder, a point at each 10-day renewal
      (0x52D77); its Cure Disease (0x56480) takes 0x22, 0x2B with 0x2C /
      0x1F, the spore's 0xB9 and 0xD7 with the rot 0xAC (spells::Facts 4
      diseases, the temple's list too); the troll's heal ignores 0xD7 (flag
      1). Every Queen monster effect is read now. The Aurak's 0xA5 also blocks spell effects (event 9, 0x4DF31 with 0).
- [x] Monsters' effects with no engine fact (v0.196.35, sweep mode
      `effects`: every monster's effect list against every byte of the
      fight / magic / cure facts). The Dark Queen: 36 found; mapped as
      Darkness's (same handlers): 0x06 no electricity, 0x5D no fire, 0x3C /
      0x7D a +3 / +2 weapon, 0x42 edged half, 0x4F the iron golem, 0x39 the
      major globe, 0x7E gazes saved, 0x6C 2d6 fire on a hit, 0x5A poison
      breath and 0xCC "breathes steam", 0x29 missiles of plus 0 avoided,
      0x84 paralysis on a hit (10 rounds); its own: 0x7B / 0x8A / 0x8D
      effects not taken, 0x86 cold double, 0xC0 cold + a fifth, 0x87
      magic fire heals (its "is healed" not said), 0xCD fire four fifths
      and + 4 saves, 0xC1 no blow harms. Left (DQK.EXE handlers): 0x75
      (0x4EF83, event 0xE, 0x22 not taken), 0x85 (0x4FFE2, no event), 0x89
      the stench (0x50221 at its turn: each foe within a square a save
      against spells or 0x1D99:0xF09 "Affected", unless 0x76; it gets 0x94),
      0xC3 (0x527D9, set-up), 0xC5 (0x52426), 0xC6 / 0xD1 (event 0xE),
      0xC7 / 0xCE / 0xD0 / 0xD3 / 0xD4 (on-hit), 0xC9 (attacker's damage);
      0x84 on the first attack only (the engine's kreen bite). The other
      eight games swept (v0.196.36): Secret none; PoolRad's mapped from
      GAME.OVR's handlers (tools/devkit/tools/fxtab.py, table DS 0x682C):
      0x5D fire / 0x72 electricity / 0x76 cold halved, 0x6F poison proof,
      0x73 edged half, 0x74 magic weapons half, 0x75 holy water 1d6+1,
      0x78 boulders dodged, 0x63 / 0x5F the boar fighting on; Gateway's
      0x5D fire half (0x13F81) - rules4 `halves`. v0.196.37: PoolRad 0x7E
      the vampire never targets one with a readied mirror (word 0x76) or
      word 0x98 + 0xFC (0x11A92 in the may-target test 0x13880); Curse 0x7E
      inert (the dracolich gaze never finds a target - monster_fx_facts);
      Darkness 0x2E = Protection from Good (0x09's handler); Champions 0x60
      charm / sleep proof, 0x61 paralysis proof, 0x53 the white dragon's
      cold breath and its breaths' path check (0x33079: one of its side on
      it - no breath), 0x4F the ghast's stench (0x13747) and the Queen's
      0x89 (0x50221): "emits an evil stench", a save against spells or "is
      affected" - the -2 to hit put on the HOLDER by both originals (their
      mistake; Game Fixes: on the one affected - SPEC 12). The 10' radius
      Protection from Evil's +2 to the saves of those next to it now only
      with Game Fixes (the originals' 0x2D runs 0x08's handler - its
      holder's). E1 (FX fuzz): Champions' "gets zapped", "lost an image",
      "Gains an item"; "stands up and grins" / "gets back up" said only
      where the program has them (not the Krynn games). v0.196.38 Death
      Knights (table DS 0xBE82): 0x41 no electricity, 0x42 the iron golem's
      +3 (or a monster of 4+ Hit Dice), 0x4B cold double, 0x4C fire none /
      magic fire heals, 0x4F the ghast's stench, 0x50 no confusion, 0x51
      the vampire's charming gaze, 0x53 electricity / cold half, 0x54 its
      3 hit points a round, 0x57 the iron golem (Secret's), 0x5D blows of
      type byte <= 1 half, 0x60 charm / sleep proof, 0x63 poison /
      paralysis proof; the Queen's 0x87 (and Knights' 0x4C) took no damage
      of ANY kind - fire only now (rules4 dmg22). v0.196.46: the fire
      minion's 0x46 (at its turn 1d6 fire to all next to it, its own side
      too - 0x1D430) and 0x4A (2d6 more on a hit, a save against spells
      for half - 0x1D7C1; when its event runs not read: taken as attack
      1's hit); Death Knights now has no effect without a fact. v0.196.45: 0x47 the death knights reflect a spell
      that isn't an area's back at its caster ("reflects the spell" - the
      original's d10 decides nothing, both branches test the same; rules4
      reflect), 0x4E their one spell 0x2F at their turn (as the computer
      casts; the effect then gone); v0.196.44: 0x48 their fear (every
      foe not 0x5C-proof saves against spells or is terrified - Fear's
      effect, fleeing; rules4 terror) - run at the fight's set-up: its
      event not read, so maybe each round in the original. v0.196.39 Treasures (table DS
      0x9E34): 0x29 missiles of plus 0 avoided, 0x5E the dwarves'
      Constitution bonus with poison too (also Darkness's 0x5E), 0x84 the
      harpy's charm (Gateway's 0x9A), 0x85 / 0x8D the stone guardian (magic,
      cold, fire, electricity half; piercing a quarter, flag-0x10 weapons
      nothing), 0x86 inert, 0x87 / 0x88 / 0x8B Gateway's glacier / name-word
      doubles (words 0x80 / 0x7F / 0x81 - a word, not a byte), 0x99 the
      yetis' fire half again, 0x9B the remorhaz's swallow (rules4 dmg22).
      v0.196.48 Treasures' last ones: 0x80-0x82 the villains' crystals
      (0x23BAC / 0x23CDE: at the fall of one holding a crystal while the
      game's flag 0x3D is set and none smashed yet - "smashes the crystal",
      every holder gone as fled; the game's vars 0x3E / 0x3C told after),
      0x8E the stone guardian (no effect of a spell), 0x90 the giant
      kampfult (attack 1's hold, "is being crushed", its turn "is crushing
      NAME" 5), 0x93 the stone golem (spells nothing, a +2 weapon in its
      stone form, its turn slows its pick), 0x94 the white gorgimera (two
      breaths, a petrification save or stoned), 0x98 the yetis' fear (0x6F
      for 2 rounds on a failed save, only while the game's 0x54 is set),
      0x8C the green hag ("changes form" / "changes back" by turns at each
      round's start - her icon stays, SPEC 12). rules4 yeti. Every game's
      effects sweep: 0 with no fact.
      Earlier, v0.196.43: 0x91 the giant rat (a hit's 5 in 100: 0x91 the giant rat (a hit's 5 in 100:
      a save against poison or diseased), 0x92 the great vilstrak (its
      moves doubled in the first round). v0.196.41: 0x9A the
      ice hound and 0x8A the hell hound (one next to it: 7 cold / fire, a
      breath save for half - "Breathes Ice" / "Breathes Fire"), 0x89 the
      giant slug (Curse's spit, 1d13 + 3); v0.196.42: 0x8F the manticore's
      six spines (its pick within 10, each a to-hit roll for 1d6 - the
      original's roll hooks left out). v0.196.40: the yetis' hug 0x95 /
      0x96 / 0x97 (0x251A0: a blow's roll of 20 "has been grabbed" - 0x9C,
      no moves -, its turn "is squeezing NAME" 2d8 / 4d5 / 6d4 and over,
      its fall lets go; rules4 yeti). v0.196.48: the 20 is the roll byte
      as the original's (a d20 of 20 counts 100, then the effects' changes -
      a Blessed 19 grabs; `Attack::roll_mods`), and its fall says "NAME is
      released" for the one let go (0x2524E).
      v0.196.49 Death Knights' event timings read (GAME.OVR's hook switch
      0x3021F, its lists): 0x4A the fire minion's 2d6 in events 2 AND 3
      (either attack's hit - was attack 1's), 0x48 the death knights' fear
      in event 0xF - the holder's turn's start (0x933C), not the fight's
      set-up: at each of its turns every foe not 0x5C saves or is
      terrified again ("is terrified" again; the original's give 0x31C4A
      adds another for-ever copy - one here). rules4 terror.
      Also v0.196.49 - an events sweep under ASan (Death Knights, ECL2):
      a monster whose attack frame is bigger than its ready one (CPIC1 0:
      40 x 24 / 48 x 24) read past the ready frame's bytes - both frames
      are made the larger size now, every game (`load_monster_icon`; the
      View portrait the ready one's). The other DAX games' CPIC frames
      all match (checked). The sweeps' endless fights (Death Knights'
      iron golems against a terrified party, Gateway's regenerating
      scrags against bare hands) are the sweep's god mode, not the
      engine's.
      v0.196.47 the Dark Queen (DQK.EXE; its hook switch's lists read out
      to know each one's event): 0x75 the beholder (Curse's rays, then
      Fear / Slow / Sleep - w0 0x21E4:0x4FD1), 0xC3 / 0xCB the gorgon (4
      breaths, a cone of 6 by 2 lines, a petrification save or stoned),
      0xC6 / 0xD1 the eye of the deep (a 13-long ray each 6 rounds - 4d4,
      none on a breath save, disintegrated as it falls; a 3-long gaze every
      turn - poison save or paralysed 2d4), 0xC4 / 0xC9 green fire (a
      spell save or 1d8 a round until dead or whole), 0xC5 (a bare / plus 0
      blow from next to it does nothing), 0xC7 / 0xD3 attack 2's venoms
      (paralysed 10 / 3d6 rounds, 0xD3 1d6 more), 0xCE crippled by venom
      (0xCF 1d4), 0xD0 the constriction (the engulf's hold), 0xD4 the
      anemone's squirt (3d4 - on the attacker in the original, on the one
      hit with Game Fixes, SPEC 12); 0x85, 0x9F, 0xD2 in no list of the
      hook switch - inert. rules4 qhits22 / qturns22.
- [x] Empty fight words (v0.196.32, fx_check's new E1: a page of the names
      alone): Champions' turn effects (runs away, is confused, goes berserk,
      is enraged - GAME.OVR 0x11936 on), "is Paralyzed" (0x10BE8), "Avoids
      it" (0x11F0E), "is charmed" (0x31EF3), "Breathes!" (0x32698), "breathes
      acid" (0x32E24), "breathes " + Fire / cold (0x3306F); Death Knights'
      "breathes " + fire / acid / death and its lightning's "breathes " alone
      (START.EXE image 0xDFB8 on; GAME.OVR 0x2ED06); Secret's "paralyzed by
      poison" (0x10CCB); the Dark Queen's breaths (above), "Suffocates", "is
      weakened", "dies from poison", "sweeps". Words a game has none of (no
      page, as its program says nothing): Secret's "is silenced", Darkness's
      / the Queen's stinking-cloud line, the Krynn DAX games' "ages"
      (profile::duel_word's kMore list; FXCHECK fuzz of all nine clean of E1).
      v0.196.33: "is weakened" (Cause Disease's weakness) in Darkness
      (0x2C55B), Champions (0x12045), Death Knights (image 0xDD6B) and
      Treasures (0x35713) - Secret has none: no page.
- [x] Darkness FXCHECK fuzz (seeds 32 / 33): F1 - a big undead destroyed by
      Turn Undead kept no down_size, its skull on one square (v0.196.33).
- [x] Queen fuzz (QAALL=1, seeds 12 / 13, 60 fights; there before v0.196.26):
      R10 against the heads (MONCHA 65 / 71 - AC -10 / -11, moves 2) and
      a lone Quick archer needing a natural 20 (need 35 at +11): 60 rounds
      without a 20 is 5% - R10's window is 100 rounds now (0.6%); a fight
      once unharmable (the dragon's body, fleeing but idle) is skipped; R3
      skips an Aurak getting up. Queen seeds 1-35 clean.
- [x] The Dark Queen underwater - closed 2026-11-15: every site of the
      24 handled (below); the last unread call, 0x95's 0x1D99:0x1017 (file
      0x2488F), read: the holder's readied weapon's type has a range over
      1 - the engine's test. Where the scripts set byte 0x3C: ECL.GLB
      blocks 1, 2, 3, 14, 15 (VMWATCH).
      The Dark Queen underwater (found round 21): game byte 0x3C set =
      under water; DQK.EXE tests it in 24 places. v0.196.10 (round 22,
      the Project's rules_round21_facts.md 3): the fire spells (Burning
      Hands, Fireball, Flame Strike, Delayed Blast Fireball, Fire Touch,
      Meteor Swarm, the Necklace of Missiles) "That has no effect
      underwater!" (a player's pick refused, the spell kept - 0x2731D;
      otherwise spent); Lightning Bolt a burst within 2 of the aim; Ice
      Storm 1d10 over 3; no missile fire; moves a third without effect
      0x96; the AI's rating (v0.196.9) - rules4 ONLY=qwater. v0.196.11:
      the party's blows (effect 0x95, the attacker's damage event 4,
      handler 0x503A5): a weapon with a range 0, a blow type other than 0
      damage / (the first blow's bonus + 1 - record 0x196, the bonus, as
      the original's code has it). v0.196.12: Fire Shield's hot flame "no
      effect" (0x57DE0 - in fights and camp, the spell spent; the cold one
      as on land); an item of spell 64 "Nothing Happens", not used
      (0x5EDBD). v0.196.13: the melee refusal's "Can't use that
      underwater" before "Not with that weapon" (0x239CC). Left: 0x5BA58 / 0x5BA89 - read (round 22): the area spells'
      picture routine (spells 0x22 0x2F 0x33 0x57 0x5B 0x73 0x85) picks
      another burst picture set under water (3 for 2) and adds one (9,
      0x14, 2) - pictures only, not followed. Read further 2026-11-15:
      those are the arguments of the Dark Queen's area-burst ANIMATION
      (0x1D99:0xF3B -> file 0x249BF: area, picture, sound) - its sound,
      then rings of small sprites (4 frames of the picture, blocks
      picture x 38 + 0..3) at random angles out to area x 3 + 1 thirds of
      a square round the aim, the field redrawn after. The engine draws
      none of it for the Dark Queen on land or under water (only the
      spell's flight): Stinking Cloud (1, 0x1B), Cloudkill (1, 0x1C),
      Fireball / Delayed Blast / the Necklace (3, 0x19; 2 where game byte
      0x22 is set or for the Necklace), Ice Storm (2, 0x1A; 3 under
      water), Lightning Bolt under water (2, 0x14, sound 9). DONE v0.202.0
      (Tom, 2026-11-15: "Test it and replicate it"): watched in DOSBox
      (Caergoth's dragons, tools/devkit/queenburst), built as the original's
      routine (Fx::Explode; the Project's queen_explode_facts.md), fx_check F4.
- [x] The Dark Queen's Caergoth dragon fight (save A, the walk in
      tools/devkit/queenburst/walk.txt): DOSBox's field is brown ground with
      sandstone walls, the engine's grass and trees - the fight's set-up
      0x2CC04 picks its look by game byte 0x22 (0x19 / 0x27); not checked
      yet (found 2026-11-15). v0.202.1: game byte 0x22 decides (DungCom1 /
      WildCom1 and the builder), the square's roof no longer - the engine's
      field now matches DOSBox's (VGA).
- [x] Battlefields, every game (Tom, 2026-11-15: "spot check each game and
      each map"): each original's fight set-up read (Curse / Secret /
      Gateway / Champions GAME.OVR area word +0x1CC, Death Knights +0xE6,
      PoolRad view mode 0x49FA, Darkness / Treasures / the Queen game byte
      0x22 (block +0x21); the 16-colour games have ONE DUNGCOM / WILDCOM
      picture block each - every indoor field of a game looks alike in the
      original too, only the 3D map's walls shape it; Darkness / Treasures
      / the Queen take the area's look) - only the Queen's differed. Every
      script block's field drawn in the engine
      (tools/devkit/fieldsurvey/survey.py: 251 blocks, nine games); DOSBox:
      the demos' fights (Curse outdoors, Death Knights, Treasures in VGA
      and in its EGA mode) and the Queen's Caergoth look as the engine's;
      PoolRad's fields were compared ground byte for ground byte in the
      play test (kobolds, slums, Podol Plaza).
- [x] Every game's demo (v0.203.0; found 2026-11-15 - only Curse's ran):
      the engine ran Curse's block 0x52 in every game; each original's
      own block, found by its DOSBox texts (Secret 1:3, Gateway 2:82,
      Champions 3:57, Death Knights 1:2, Darkness / Treasures 1:4, the
      Queen ECL.GLB 7; `demo_place`). Then: Secret's stopped at Capet's
      player menu (an NPC whose target fell got the menu - after_attack
      now asks ai_controls); Treasures' NPC fighters fought bare-handed
      (their files' class flags 0 - the original's loader works them out
      from the levels, GAME.OVR 0x17899; DOSBox memory: Lorac 8, his
      sword kept readied) and its pages typed a letter at a time (its
      letter routine has no wait - the page appears whole); the Queen's
      three NPCs read from MONCHA.GLB. Checked: tools/devkit/demos.sh -
      all eight (PoolRad has none) run to their end and the title.
      Note: DOSBox runs Turbo Pascal's Delay ~3.4x fast here (Treasures'
      DelayCnt 1191 at 12,000 cycles: a DELAY of 600 ms shows ~175 ms) -
      the engine keeps the program's milliseconds, so its demo pages and
      fight pages stay longer than in DOSBox.
- [x] (the Dark Queen's ground, an older entry's tail) The scripts do
      set it: sweep events VMWATCH=3c (Queen, 44 of its blocks swept) -
      ECL.GLB blocks 1, 2, 3, 14, 15. The Dark Queen's ground 0x46: done
      (v0.196.24) - 0x50A77 is inside the kapak's acid layer 0x50A0E
      (0x9C's, its death), not 0x9A's (the Bozak's is 0x509AE); the
      engine's lay_acid_spread (2026-11-14: the reading above was wrong);
      Gateway's magic-user's
      distance for multi-square fighters: as the engine (2026-11-14 -
      0x41743 builds the scan with the walls passed over and takes the
      target's entry; the scan measures each pair of squares, Curse's
      0x3FD5D, and range() takes the least of each pair, 2 a straight
      step and 3 a diagonal - the same); a computer spell
      with a casting time aborts at its start, not as it goes off; Darkness
      / Treasures memorized places 84-140 (the engine's fighters hold 84) -
      read (round 22): every MON*CHA record with spells keeps them under
      place 84 (Darkness 41, Treasures 20), and the party's are packed into
      the first 84 (party.cpp pack_memorized) - only an 85th memorized
      spell is out of the computer's reach (Quick);
      Secret's chooser gate on effect 0x44 - read (round 22): the AI's
      chooser 0xD4C6 (0xD4F0) returns no spell for one with 0x44, as its
      cast (0x2DB00) - v0.196.20: can_cast off at each round's start
      for a feebleminded one in Secret (rules4 ONLY=sfeeble).
- [x] Round 19 left (round 20, 2026-11-10: "moves / 2" the same test;
      the Queen's morale figure kept; ground 0x46 and Gateway's distance
      moved on to Round 20 left): the Dark Queen's ground 0x46 (laid by
      DQK.EXE 0x50A77 - effect 0x9A's handler; its try 0x2E479: under 7
      Hit Dice and not driven, no step) - the engine lays no such ground,
      that ability not followed; the Queen's morale figure [0xC2DE] is
      never set to 100 (BSS, kept across fights) - the engine's 100 at each
      fight's start, Curse-type (0x10245); whether the step routine's
      "moves / 2" test is the engine's f.moves < 2 (now the guard there, as
      its routine's end) - not compared in DOSBox; Gateway's magic-user's
      distance is its scan list's length / 2 - range()'s here (multi-square
      fighters may differ by a square); the Dark Queen's packed caster
      levels' cap of 31 (charms 10 / 63 / 81 / 96 / 120, clouds, Prayer,
      Mirror Image, Power Word Stun, Otto's) not in the engine - moot while
      no caster past 31 casts them (MONCHA.GLB: Sir Discore's knight 34
      casts Heal / Cure Critical only); its 0xFF-class garbage level.
- [x] Round 18 left (round 19, v0.193.0): the Dark Queen's caster level is
      res 0xB4E0 for EVERY spell (29 call sites with the overlays' - the
      effect setter 0x5B3D9 / its duration 0x5B2FB, the damage handlers;
      round 18 saw the resident three) - queen_power already is it; its Yell
      skips the held (taunt, all three Krynn games); ITEM.DAT 218's 0x8C and
      0x5FDB0's (a once-a-day marker: "feels better", 0xB9 gone, 0x8C for
      1440 minutes) - moot: 0x8C's only fight reader is the finder's taunt
      test (the yelling kender is never in its own side's list, no monster
      carries 218, the computer never yells); its step by its mood rows
      (qstep.py, rules4 aimood). Also found: the Queen's clouds laid ground
      0x1E (Stinking Cloud) and 0 (Blade Barrier - off the field!) - now
      Darkness's 0x1D / 0x1C / 0x1B and the knives' 8d8.
- [x] Round 18 left: the Dark Queen's caster level - DQK.EXE res 0xB4E0
      is called only by the magic resistance roll (0x6FDD), spells 9 / 64
      (0x558A6) and 79 (0x26D93): where its other spells' levels come from
      (0x2FFC:0x10F9?) not read - the engine uses queen_power for all; its
      Yell (0x6CF5) skips the held (the guard list) - the engine's taunt
      doesn't; ITEM.DAT 218 (type 47) carries 0x8C while readied, and
      0x5FDB0 gives 0x8C for 0x5A0 outside fights - not followed; the
      Dark Queen's computer step (its move step 0x2E94D's step routine)
      still the engine's own, its mood rows not read.
- [x] Round 7 left (round 17, 2026-11-10: Treasures' 0x3B moot - none of
      its items or monsters carries it, no handler to follow; the training
      spell list offered - done by round 9's rules4 trainspell, all nine
      games; round 18: the Dark Queen's 0xFF-class spells' caster level -
      res 0xB4E0 leaves it unset (stack garbage, read only by the magic
      resistance roll 0x6FDD) - not reproducible, the engine's 12 kept). Treasures' effect 0x3B's handler (none of its items
      has it - round 10 left it: nothing in the game carries it). The Dark Queen: its weapon name's trailing space (0x9FDC not
      read); its fight pages' rows after a hit (each page from row 10 here:
      its print routine 0xB14E takes the row from its 137 callers - the
      damage text 0x8F04 not followed through) and the box's page-full wait
      (0xCEEA: a key, cleared, on from the top - rows past 21 dropped
      here); turning (menu and computer: taken as Darkness's - its routine
      not found yet; its turn table at DS 0x5A6A, 11 a row, 99 first); its
      0xFF-class spells' caster level (uninitialised in res 0xB4E0: 12
      here). (Round 8 did the weapon space, the pages' rows and full box,
      turning, the moon's extras, Death Knights' items, Champions' finder
      limit and can-learn.) When each original shows the training
      spell list at all - not compared. Gateway's test save A remade
      2026-11-09 (make_saves.sh).
      [x] 2026-11-09: Death Knights' Add Character list was always empty
      (the NPC byte read at Darkness's 0x147, past its 0xD8 record - now
      0x3E), its saved games' members are .GAM, and an added character's
      .WIZ spells were never read; Champions' list read Curse's 0xF7 (its
      NPC byte is 0xE7). make_saves: Knights B, Champions C.
- [x] Tom: Darkness's, Treasures', Death Knights' and the Dark Queen's
      computer never uses an item (their item routine is compiled out or
      never keeps one - round 8 - kept as the originals). Tom, 2026-11-28:
      "Have that as a Game Fix" - v0.226.3 **Monsters' Items** (kFixAiItems):
      the earlier games' item routine there; rules4 use (on: a wand used in
      all four, off: never - FIXOFF), fightfuzz 25 fights each, 0 problems.
- [x] (closed 2026-11-27: superseded by PoolRad's play-through to the end - the Project's claude/playthrough_poolrad.md) Pool's story beyond the nomads' camp: targeted differ runs only
      (scripted places), fights judged by the rule checks. 2026-11-07
      (part 17, claude/playtest_poolrad.md): every event square of
      Valjevo (5:3-7), the Buccaneers' base (6:1), Zhentil outpost (6:28),
      Sorcerer's island (7:22/23), the kobold caves (8:13), the lizard
      men's keep (8:16), Stojanow Gate (2:9) run against the original
      (saves made in the block, a scenario a square, the choices of its
      first menu each). Fixed (Pool): the NPCs' share of treasure coins;
      the step leaves the menu line drawn; size-0 NPC icons small; the
      field's scattered pieces (ovr11 +0x0, d100 a square) and no
      tables-in-rooms d10s; no Cast in a no-magic area (fight menu, the
      computer, camp - Curse / Secret too); PROTECTION runes in the box
      only after a CLEAR BOX; a text's hanging last space; PIC 0x78 and up
      not big pictures; a script's move after the step keeps the old view
      (SPRITE OFF redraws at the new square); C04F written by scripts and
      CALL 2C90 taking the square's flags again (Stojanow's ettins' Flee).
      Left: the silver dragon's
      cave (6:19), the wildernesses 25 / 27, the graveyard's north, the
      finale (Tyranthraxus); the computer's first fight turn (known, its
      d8 / d4 / d7 rolls); the wyvern fight's first turn order (8:13,
      after a surprise); Dirten's small icon 2-3 pixels at the head
      (fixed v0.176.x, below).
      2026-11-15 / 16 (v0.203.3): the wildernesses walked - saves the
      playsim makes and both games load ("begin": the original stops at
      its party menu), walks from OVPATH (the shortest way across 25 /
      26 / 27, the place squares avoided), the menus after each place
      worked out by mkwalk.py, each move's encounter die told 1 (CALM -
      the original met none on those walks; its dice restart from its
      seed at each load, so far places got bases of their own:
      walkbase.py). Places run against the original: 25 - the silver
      dragon's cave (every branch of ENTER / STATE NAME / the dragon's
      menu), the anhkhegs (8,24), the caravan / guards squares (nothing
      happens there with this save, in both); 26 - the abandoned camp,
      the city's north edge (CITY / LEAVE / GRAVEYARD), east edge (NORTH
      / LEAVE / BOAT / SOUTH), west edge, the rowboat (YES -> the
      pyramid, ENTER; NO); 27 - the ruined castle (ENTER / LEAVE), the
      kobold horde (6,14), the boat at 9,29 (TAKE BOAT / STAY). Fixed:
      the status line kept as the wilderness drew it when a block
      without a map is entered (the cave: 10,9 where the engine showed
      the 3D square 15,4); a block's first run entered from the
      wilderness redraws with the wilderness frame (state 3) - no rope
      round the 3D view until the new-block handler draws it (the ruined
      castle). Same in both but for the kept differences (the lit menu
      word / boxed list line, the seam's position line, a fight's
      scattered field pieces - the dice) and DOSBox's monster loading at
      12000 cycles (the text before a fight still up at its shot).
      v0.203.4 (the graveyard): BEGIN after a load clears the per-block
      words 0x4C00-0x4C1F (0x4C20 kept) unless the saved block is the one
      the program was in (0 as it starts - Phlan's block 0 keeps them) -
      DOSBox memory: a city block 14 save with them set loads with them
      0; the graveyard's first run then finds 0x4C00 = 0 and puts the
      party at its entrance 0,4 E, as the original does after every load
      there (the engine kept the saved square). Its squares can't be
      reached by saves then, and walks to them meet the original's
      random encounters (skeletons at 2,5 on the third step - its dice,
      not the engine's), so its events are still unchecked. Left too:
      the finale (Tyranthraxus).
      v0.203.5-6 (Tom, 2026-11-15: "play them out"): the original's own
      dice in the engine for the differ (playsim TPSEED / TPSKIP: Turbo
      Pascal's Random, seed 0 as the DOS copy's - the seed equal after every
      step, DOSBox DS:0x4428), and dosbox-auto's "randlog" (every draw with
      its callers; tools/devkit/differ/dicediff.py lines both lists up).
      The graveyard's skeletons (2,5) now meet in both, the battlefield and
      placement the same; the fight matched draw for draw to 954 after
      fixing the dice's order (LOAD MONSTER's icon colours' five d6, every
      fighter's d100 in the next-fighter scan, the computer's item and
      spell d7s rolled before their tests) and Pool's Quick cleric turning
      undead before its spells (as the original's ovr10 +0x169).
      Dropped (Tom, 2026-11-16: function checks, not reproductions - CLAUDE.md):
      no more draw-for-draw chasing. The graveyard by function instead:
      each of its events (texts, menus, the marble chest, the tower doors,
      the stinging trap, the fumes, the robed man's join, the knight's
      gifts, the crypt's body) driven in the engine and checked against
      its script's own conditions and effects; its monsters (skeletons,
      zombies, wights, wraith, spectre, mummies, the giant skeleton)
      against their records and AD&D (drains, immunities, paralysis,
      disease, turning); DOSBox only for what a screen shows.
- [x] Tom: Dirten's graphics (PoolRad). The original builds a character
      icon by loading head / body with a see-through plane made from
      their colour 0 (ANDed, ovr18 +0x32F), then recolours (START
      0x649C) - a part recoloured to 0 stays drawn. The engine took
      colour 0 as see-through after recolouring: Dirten's record (size 0,
      every colour 0 - made by the part 13 tools' saves; a real ADD NPC
      gives size 2 and d6 colours, checked in DOSBox at the bishop's
      study) lost his outline over the wall behind him. Now an icon with
      a colour nibble 0 keeps its own see-through plane (Pic4::own_mask,
      every 16-colour game - Curse's loader is the same, alter_icon_facts
      1.6; also the icon editor's black parts): battlefield, View's Icon
      Portrait, the Companion's Party view, the editor's pair and big
      preview. View's Icon Portrait drew Pool's NPCs from CPIC (not
      Pool's rule) - now their own icon. Differ: Valjevo 12,15 (/C, the
      first fight screen) 0 px at Dirten (DOS memory: slot 6's pixels and
      plane = the model; WARRIOR, Bakshi, Phineas too); the bishop's
      join: the record identical with the d6s told.
- [x] Claude: the fight panel's weapon line - PoolRad's original wraps
      "TWO-HANDED SWORD" (16 letters) to a second line (SWORD at column
      23 of row 8), the engine fits it on row 7 (panel_text's 16
      columns). Find the original's margin (and Curse's / Secret's).
      (2026-11-07) The originals' boxed print (cols 23-38, rows 7-9, the
      same box in all eight games) takes a word WITH its trailing space
      and the names keep their last word's space (" " / "s " added):
      PoolRad / Curse / Secret / Darkness / Champions / Knights (one
      routine - PoolRad START 0x77F8) put a word on the line only if its
      space fits too (and split after - ! , . : ; ?); Gateway / Treasures
      (GAME.OVR 0x51EC5) drop a space just past the box and end the row
      after a word on the last column (status a row lower). Now
      `panel_box_text` (also Kalistes' weapon line). Differ: Dirten's
      scenario unmasked 0 px (558 px before). Left: the Dark Queen's
      print not read (kept the old fit); the fight messages (pages) keep
      panel_text - whether the originals print them through the same box
      not checked. 2026-11-08: they do (PoolRad ovr14 +0x2FA; the same
      routine in Curse / Secret / Darkness / Gateway / Treasures /
      Champions): the name printed as it is, the words through the box
      from the next row, the next print at the box's last row + 1 (+1
      after the last column); the target's name in its colour before the
      blow; a fall after a hit goes on below the hit's words ("goes down"
      / "and is Dying", or "goes down" + the name + "is killed"), the
      rows above kept. Now show_page / down_page(after_hit). Proved with
      the differ's new frame capture (DOSBox AUTODOS_FRAMES, the
      playsim's PAGESHOTS): every fight-page row layout (colour + width a
      row) the engine showed in the kobolds / slums fights that the
      original also showed matched (18 / 3 shared layouts, the rest other
      names / dice); pixel-identical pages need the computer's dice (not
      told yet). The Dark Queen's message print still not read.
- [x] Claude: does Curse's / Secret's step also leave the exploring menu
      line drawn under a VERTICAL MENU, keep the old view after a script's
      move, and lack the field's d100 pieces (Pool's fixes, Pool only)?
      (2026-11-07, the originals' code; facts in the Project's
      claude/crossgame_pool_fixes_facts.md.) Field: the d100 scatter is
      Pool's alone (no such routine in Curse / Secret / Darkness /
      Gateway / Krynn); tables and chairs in rooms (d10s) are in Curse's
      (coab sub_370D3, GAME.OVR 0xD936), Secret's (0xEC85), Gateway's,
      Champions' and Death Knights' builders, NOT in Darkness's (0xBD45)
      or Treasures' (0xCC56) - no dice there: the engine rolled them for
      both, fixed (rooms off for the VGA games). Menu line / old view:
      Curse's main loop (coab ovr003 / ovr015) is Pool's - no clear on a
      step, the view drawn before the square's script - but every move
      in Curse's, Secret's and Darkness's scripts is followed by its
      redraw (CALL 2E10 / 2DCB / CALL 1 or END) and every vertical menu
      by a wait that writes the menu line (PRESS BUTTON / PRESS KEY), so
      neither difference can show there: no change. Not run in DOSBox
      (no reachable case); Curse's DOSBox starts with "start STING
      STING" (no title, no code wheel).
- [x] Tom: the party list beside a menu line (exploring, camp, Magic,
      Alter) shows the chosen member in white letters, as the originals do;
      should it get the white box too ("lists' lines too")? Krynn's Modify
      marks the stat being changed in magenta. Tom, 2026-11-06: the party
      list keeps the white letters, no box (no change); the Cheats
      Trainer's Modify was unmarked in v0.173.0 by a misunderstanding;
      Tom: you can't tell what you're changing - the marking is back in
      both (v0.173.1).
- [x] Tom (2026-11-06): Right Hand / Left Hand setting for the Play
      Test's keys (Settings key; next version).
- [x] v0.221.2 (the PortMaster session, 2026-11-26; numbered 0.221.1 beside the other session's): **Treasures' new characters got Darkness's 1,500,001
      experience** (a new thief came out at level 11, a fighter / magic-user / thief 6 / 9 / 11) - the original
      gives 22,600 (two classes 11,300 each, three 7,533: GAME.OVR 0x1A422, Modify's test 0x1BEDF; DOSBox: a
      new elf thief, level 6, 22,600). Since Treasures was added: the oracle wrote Darkness's figure for both
      games, so the check agreed with the mistake. Now `create.start_xp = 22600` in its profile, shared out
      rounded down; Modify asks those three figures there; the oracle reads them from the program. Playsim:
      thief 6 at 22,600, fighter / magic-user 4 / 4 at 11,300, fighter / magic-user / thief 3 / 3 / 4 at 7,533
      (the stock Cherrod's levels). Not checked in DOSBox: a multi-class's figures on screen, the hit points'
      range. behave: treasures 156, darkness 155, gateway 3 pass, 0 fail - after two checks of their own were
      put right (Gateway's list colour to the at-or-past limit rule; the original's Restoration cases run
      with AD&D 1E's Level Drain & Restoration held off - a drain an earlier check left in the level book
      had fitted one case).
- [x] 2026-11-26 (the PortMaster session): **every behave suite run in all nine games** on 0.221.2
      (toggles_build.sh, toggles.sh: own, matrix, levels, economy, features, rules4, toggles) - 0 failures
      once the oracles were there (most were gone from scratch: 60 "oracle missing" lines; new
      `tools/devkit/oracles_all.sh` makes them all). Left by design: `behave levels` values / multi have an
      oracle for Curse, Darkness and Treasures only. Not run: fightfuzz, campfuzz, navcheck, the events oracle
      (oracle_events.txt has no generator in the repo).
- [x] 2026-11-26 (the PortMaster session): fightfuzz (seeds 1126 and 77, 30 fights each), campfuzz (200) and
      navcheck (150) in all nine games on 0.221.2 - 0 problems, after one false alarm of the check's own was put
      right: R18 took a readied item's own effect (the kender's hoopak, effect 7) for a fight-end loss when
      Quick's end readied the member's earlier weapon again (fight_check's party_ready).
- [x] v0.221.4 (the PortMaster session, 2026-11-26): **Exit in a treasure's "Take: Money Items Exit" left the
      whole treasure** ("There is still treasure left ...") in every game but PoolRad - the original goes back to
      View Take Pool Share Exit (DOSBox, Treasures: the old tower's fight won on Quick, Take, Exit; PoolRad was
      seen so before). Now every game's. Found by the port's Speed test in Darkness (a save one step before a
      fight: SAVE=A AREA=1 BLOCK=20 TELE=2,1,0 SAVENOW=A - such a teleported save does NOT load in the original,
      "Unable to load 1 from 8x8d0"). Playsim (Darkness): Take, Exit - the treasure's menu, Take lit; Exit again -
      the question. navcheck Curse / Darkness / Gateway 0. Not run in DOSBox: Curse, Secret, Gateway, the Krynn
      games (the same menu code in the engine).
- [x] v0.221.20 (Tom OK'd, 2026-11-27: the port's TODO "library.cpp is tied to Arduino's files"): **the scan's rules for
      where a folder's game is are on the platform layer** - `src/game/game_find.h` (header only, so the port's and the
      Android app's build lists need nothing new): the .DAX files in the folder or one / two down, the HLIB games'
      DISK1-3 up to three down, Unlimited Adventures passed over, _CYD / Launcher / GBC skipped. The boards'
      `app/library.cpp` and the port's `src/library.cpp` both call it. A walk down keeps one folder open and a name
      a level (the sub-folders taken by name, so the same one wins on every card). Checked: host tests (new cases in
      test_platform: GOG, Steam, DISK1-3, UA, none, no files left open); the port's old and new scans on the 19 GOG /
      Steam folders, the same; the 2.8" classic firmware in QEMU - the same games found (GOG Curse, Steam CURSE,
      the Steam Dark Queen, UA passed over), loop()'s stack 3,008 bytes left at its lowest (1,024 before), heap and
      static RAM as before.
- [x] v0.221.19 (found checking v0.221.18 by the port's buttons): **a save made in Throtl's Inn, loaded: the Inn's camp
      left to "Move Encamp"** with no town - the original (DOSBox, the same save) is back at "Where do you wish to
      go?". PROGRAM 9 ends the script; on the overland the engine then waits for the player - an outpost's script goes
      round again as any outdoor menu place's (`marker_screen()` there now). A new game's way had worked by chance.
      Checked: the same save in the engine's test program - the Inn, Exit, the Armoury after it; host tests; behave
      Champions / Knights; navcheck and a monkey run in both, 0.
- [x] v0.221.18 (Tom, 2026-11-27, on his RG40XX H: "the graphics are all messed up in Champions"): **Champions' outposts
      drawn as the overland** - Throtl's Armoury after Buy / Exit and the town menu after it lost the frame's divider,
      the party list and the place line; the Inn showed the overland map, and the map stayed behind the town's picture
      after it. An outpost is a script's menu in the overland's mode (area word 0x4BE6 = 0), so every redraw took it
      for the overland. Now a small picture shown there makes it a town (`kr_town`) until the overland map's BIGPIC
      or a step on the map; the drawing asks `marker_screen()` / `kr_map_up()` (the steps, keys and cheats still go
      by `kr_overland()`). And Champions' camp has its campfire (PIC 59, as Death Knights') inside the view's frame.
      DOSBox (a new game from the GOG save: Load A, Begin, the story to Throtl's menu), the same steps in the
      engine's test program, the screens set side by side: the Armoury (Buy's list, Exit, Exit), the Inn (the camp,
      its Exit), the Hall (the party menu, Begin), the Commandant, Next's page, the Temple (Heal's list, Exit), Leave -
      No - Encamp on the overland and its Exit. All alike but one: after the Inn's camp the original's place line
      still says "CAMPING" until the town is entered again (the engine clears it) - left. Checked: host tests;
      behave Champions / Knights; navcheck Champions / Knights 0; a monkey on Champions' overland start 0.
- [x] v0.221.14 (the PortMaster session, 2026-11-27): **the aim opens on the fighter itself** - every spell, item
      and weapon Aim ("Range = 0"), and after each Target of a several-pick aim it is back on the caster. DOSBox,
      Curse's tavern fight: Bless, the Dust of Disappearance, Cause Light Wounds and Magic Missile open on the caster,
      a weapon's Aim on the fighter ("Range = 0", no Target word there); the Dust's aim back on Mathew after each
      Target (Darkness's weapon Aim was seen so before, v0.211.6). PoolRad too (DOSBox, the slums' kobolds at 7,1
      from an engine save): a weapon's Aim ("Range = 0"), Sleep, and Bless - aimed when it goes off after "Begins
      Casting", as the engine does - all open on the caster. The engine opened a spell against enemies on the
      nearest enemy, others on the nearest other. Playsim, the Dust: T, N T, N N T, N N N T - MATHEW, MARK, TRAVIS,
      SHARA invisible, the same four as the original's save. The Dark Queen unchanged (not seen). The test pumps
      (sim's fight loop, sweep's) step off the fighter to the nearest foe themselves. Also: Gateway's maze fight
      fled keeps its fallen (below, (e)). Checked: host tests; behave all games but the Queen (Curse's one failure is
      the missing events oracle, as before); navcheck Curse / Darkness 0; fightfuzz Curse / Gateway 0.
- [x] v0.221.12 (the PortMaster session, 2026-11-27): **the party's own spells and items in a fight were cast on the
      whole side with no aim** when the spell's table row names the party (byte 7 = 4: Bless, Haste, Invisibility 10'
      Radius, the Dust of Disappearance ...). The original aims them as any other: its fight's target routine reads only
      byte 6 (Curse GAME.OVR 0x155DB; the same single reader in PoolRad, Secret, Darkness, Gateway, Treasures,
      Champions, Knights - byte 7 is read only by the camp's), and Bless's own routine (0x2FC55) keeps the aimed ones of
      the caster's side not next to an enemy. DOSBox (Curse, the tavern fight from the engine's save): the Dust opens
      "AIM: Next Prev Manual Target Center Exit" on Mathew, four picks (Target on himself counts), Exit takes it - the
      game saved after: the four picked "invisible" (effect 0x47, each its own 2d10 x 10), the other two not; Bless
      aims, on Shara. Now: the aim's count by byte 6 (the Dust 4, Bless an area of 2), the aim opening on the caster
      for a spell of their own side. The Dark Queen keeps the old way (its own engine, not checked). The computer's
      spells are as they were (combat::ai_targets). Playsim: the Dust - aim, Target / Next, the picked "is invisible";
      Bless - aim, "SHARA is Blessed". host tests; behave curse / poolrad / darkness / gateway.
- [x] v0.221.11 (the PortMaster session, 2026-11-27): **Curse's camp on the travel map** ("Enter city Journey on
      Camp" - Camp) showed the camp's words under the map. The original (DOSBox, the edge of Tilverton, the stock
      party): the camp's own screen - the camp picture in the view's yellow frame, the party list, "7,13 E 00:00
      CAMPING" - and when the camp breaks the map back as it was, no party list or position line over it. Now the
      same: the map's rows wait on the card (_CYD/CAMP.TMP) while the camp is up; after the camp's script move no
      party list is drawn over the map. Playsim from a save at the travel map (SAVE=A AREA=1 BLOCK=80 SAVENOW=D):
      Camp, View, Exit, Exit; Camp, Rest 3 hours, Exit - the map as before; screenshots set beside DOSBox's.
      host tests, navcheck (Curse, Champions, Knights; MCAMP=4) 0.

### Done (the earlier list)
- [x] v0.259.2 (Tom, 2026-12-04, a player's report: "NOT IN GAME" casting Champions' god spells - the engine's "Not
      in the engine yet."): **the gods' special spells 101-107** had no entries in Champions' tables (Death Knights'
      lacked 101). The original's handler table (GAME.OVR, far pointers 4 x spell) gives each the handler of the
      spell it copies - Protection from Evil 10' Radius, Silence, Detect Magic, Remove Curse, Bless, Charm Person,
      Burning Hands - with its own row (range, time). Checked: sweep `spells` (now booting into MAREA / MBLOCK,
      a cleric casting code-2 spells) - all seven cast by a cleric in a Champions fight, Death Knights' 101 too;
      `campspells` - 101, 103, 104, 105 in camp (101's time from its own row: 2 a level, the base spell's 10).
      Not checked: Bless's "not on those engaged" for 105 (the engine keeps it for spell 1 only, as for the Dark
      Queen's and Death Knights' Bless specials); Sirrion's Burning Hands in DOSBox.
- [x] v0.258.0 **Stacked AC Bonuses** (Tom, 2026-11-30: his answer to the ring question - "Make it a cheat called
      'Stacked AC Bonuses' ... all armor, shield, and ring of protection (and amulet of protection ...) would add
      together, none overlapping"): the Cheats page's fifth switch; `behave features` K12 passes in all nine games.
- [x] v0.257.1 (Tom, 2026-11-30, the port's Character Editor): **the most hit points' game limit** was Modify
      Character's new-character bound (PoolRad: Constitution once - a 5th-level fighter with 18 held to 54); now
      every level's die at its highest with the Constitution bonus each (`create::hp_trained_most`: 70). Playsim
      EDITTEST, all nine games' save A. Tom's Ring of Protection +3 in PoolRad: the engine agrees with the original
      (DOSBox, the engine's save: banded mail +1, shield +2, the ring - AC -3 in both, the ring giving nothing over
      magic armour; with plain armour it counts - seen in the engine only) and with DMG p.130 - his question in Tom's section.
- [x] v0.217.0 Continue for front ends (Tom, 2026-11-24, the Android app's chooser): `play::newest_save`,
      `play::continue_game`, `plat::file_stamp` (weak); SPEC beside Save Slot Info. Checked through the port, nine GOG copies.
- [x] v0.215.0 AD&D 1E Level Drain & Restoration, one switch (Tom, 2026-11-23): the books' drain and Restoration
      with the level book `_CYD/<folder>/LEVELS.TXT`; left out the time limit, 0-level, undead, ageing (SPEC 12).
- [x] v0.202.1 (the port's sanitizer run, 2026-11-15): `panel_field_sig` shifted -1 left (no fighter's
      turn) - undefined before C++20, the port builds C++17; the value is the same.
- [x] v0.201.2 (the port's button test): the Dark Queen's knights read "Monk 9" on the Companion's
      Party view - `PanelMember::knight` (the Krynn games and the Dark Queen; its magic-users stay
      "Magic-User" as that game calls them).
- [x] v0.201.1 (found by the PortMaster port's button test, 2026-11-15): the Dark Queen's Create
      Character form showed TWO boxes (a choice and Done) and Select / A acted on the choice - now one
      highlight as Modify's (Tom's rule, 2026-11-14): Done unboxed while the cursor keys are on the
      choices; Left / Right take the highlight to the menu line (the first press lights Done), Up /
      Down back. A tap on Done still picks it.
- [x] v0.200.9 (Tom, 2026-11-15, from the PortMaster port's session): `play::titles()` -
      the title screens are up (the port keeps its Companion off them). The boards don't call it.

- v0.116.4: Secret's temple Raise Dead checked in DOSBox (Con - 1, own
  and in use; the maximum HP kept) and made so.
- v0.112.0: Secret's sound effects (Tandy / PC speaker) from its program's
  driver, as Curse's.

- v0.111.0: Secret's Create New Character (its words, races, rolls, 200,000
  experience, silent training's spells) and Modify (Add / Subtract).

- v0.110.0: Secret's Add Character - its own characters and Curse's
  (without items or money, as the original takes them in).

- v0.109.0: Secret's spells past 100 - Death Spell, Disintegrate, Globe,
  Stone to Flesh, Flesh to Stone, Delayed Blast Fireball, Mass
  Invisibility, Power Word Stun; its monsters' magic resistance.

- v0.108.1: Secret's training - free, its own hit dice, demihuman
  clerics' limits; the temple's list with the shop's bar.

- v0.108.0: Secret's temple - free, each cure at once with its own words
  ("can see!", "is ressurected" ...); its shops' Take / Appraise words,
  Appraise's values (Curse's halved), the priest's / shopkeeper's coins
  words.

- v0.107.0: View Character's menu in every game - Spells, Trade, Drop,
  the paladin's Heal and Cure (they weren't in the engine); Secret's View
  shows its money and the readied weapon / armour.

- v0.106.0: Secret's monsters - iron golem, cockatrice, remorhaz,
  pyrohydra, umber hulk, the dragons' breaths, the giant slug's spit, the
  dreadlord's immunities.

- v0.105.0: Secret's spells say its own words ("is Blessed", "falls
  Asleep", "is Hastened" ...) in fights and camp; its Heal, Harm, Elixir
  of Youth and the druids' Charm Person or Mammal / Cure Light Wounds;
  its item words (Use ... Select).

- v0.104.2: Pool's area 3 walls (the "unsettled areas" round Phlan,
  the Temple of Tyr) from their own tiles - they were drawn from other
  areas' tiles since v0.85.2 (Tom: "made up of tiny icons"); Center in
  fights centres the view on what's aimed at, Manual's empty squares too,
  and the Manual square keeps the view with it (Tom).

- v0.104.1: the ESP32-32E boards' amplifier stays on from Play's start
  (its ~100 ms wake-up ate Step and Hit on Tom's 3.5").

- v0.104.0: keys and game-screen words light up as the stylus touches,
  not as it lifts (Tom); the tap still acts on the lift.

- v0.103.6: the S3's touch kept in its active mode; its sound output and
  amplifier stay awake (the amplifier's 100 ms wake-up ate short sounds);
  every board's amplifier off only after the sound's end has played.

- v0.103.5: the S3's touch read by a task of its own every 10 ms (quick
  light taps were missed while the loop worked); Recalibrate Touch on
  the S3 too.

- v0.103.4: the S3's touch polled every time (its INT pin no longer
  gates it) and reset as the maker does; a capacitive press starts on
  its first reading; the S3 marked tested (Tom: Pool, Curse, Secret
  play on it).

- v0.103.3: the crash at Play on the S3 (and Secret's): loop()'s stack
  ran out - play::open split into steps (the classic boards had under
  200 bytes to spare there too; now 2.1 KB), 16 KB of loop stack on the
  S3 / C5; the memory log shows the stack left.

- v0.103.2: the library's pictures only from the files the scan made
  (Tom) - a start without them for this screen makes the missing ones
  first; the page never decodes.

- v0.103.1: S3 fixes from Tom's first run - the codec set up from the
  main task, the card's DMA kept out of the PSRAM, crash lines in the
  Restarts log; the library page's triangles come first; the picture
  files' problems noted in the Memory log; the S3 in QEMU (`qemus3`).

- v0.103.0: the library page as Tom picked it - full-width art,
  top-justified, Rescan / Settings in the header, tap thirds (round),
  faint triangles.

- v0.102.0: the SNEG Launcher's box art on the library pages (Tom), the
  game's name centred over it.

- v0.101.0: Secret's camp magic - 7 spell levels, spells 101-117,
  its names, words, counts and Display as the original's.

- v0.100.0: Secret's start (the opening texts, block 17), the walls of
  Priam's house (LOAD PIECES 127 kept the set), the treasure and camp
  screens as the original's; " CAMPING" on the position line (Curse too).

- v0.99.0: Secret's fights - its tables, monsters (439-byte records),
  their effects in its own numbers, most words; Turn left out until its
  table is found; CALL 2DCB redraws the 3D view.

- 2026-10-12 (Tom): the C5 boards work with v0.94.1 (Home, the scan, a
  Secret Play Test) - marked tested.

- v0.98.0: Secret's item names (the records' own) and its word table /
  types.

- v0.97.0: Secret's View Character in its own layout, pixel for pixel
  the original's (DOSBox, the GOG party).

- v0.96.0: Secret's scripts read and write a character through its own
  field switch (race in its numbers, HP, levels, gems, status).

- v0.95.0: Secret's rule tables in its own shapes (levels to 18, 7 spell
  levels, 119 spells, its race order) - the GOG party's values come out
  of them; a ranger learns only the druid spells of levels he has slots
  for (Curse: the same, its druid spells are all 1st level).

- v0.94.1: the C5 hung at Home drawing the first icon (Tom's logs, both
  C5 boards): the drawing held the SPI bus the card shares there. Card
  reads while drawing (icons, journal pictures, the PDF book) no longer
  sit inside one display transaction on that board (`ui::card_draw_begin`).

- v0.94.0: Secret's party menu, Load Saved Game and Begin (Priam's house
  at 3,3 S); script blocks found across ECL1-3; the Play Test opens under
  Dev Tools.

- v0.93.1: Secret's race numbers (human 6, Curse's 7) turned into Curse's
  when read, back when written.

- v0.93.0: Secret's characters and saves - its 439-byte record in and out
  of the engine's (Curse's) layout with an extension for what has no
  place there; saves without the script's bytes; .STF items (67 bytes),
  .SFX effects, .WHO characters.

- v0.92.0: Secret of the Silver Blades - its scripts decode (Curse's
  opcodes but 0x3C / 0x41), its frame bars (tiles 52-59 through a tile
  window), font (8X8D5), title, credits; Screen Test and Walk Test work.

- v0.91.1: the platform layer - the game code (src/game: play, fights,
  Screen / Walk Tests) and the engine use only src/platform/*.h (time,
  log, memory, files, sound, memory log); boards: hal/platform_esp32.cpp;
  PC: tools/host (the playsim and sweeps run on it; CI builds the game
  code with no board headers and tests the PC side).
  Found by its tests and fixed: a script's treasure with no fight (COMBAT
  with no monsters - Curse ECL1 block 80) crashed since v0.86.1 (the
  fight's fighter blocks weren't made for the party).
- v0.91.0: one Settings screen everywhere (Home, the game's page, the
  Game menu's Settings tab): board keys + comforts + the game's own.
- v0.90.0: Tom's questions on the Cloak of Elvenkind (95 in 100 is the
  originals' own code - answered) and the Flame Tongue: the Game Fixes
  switch (Pool's Flame Tongue as AD&D, files kept as the original's), the
  Flame Tongue's blows fire in both games; Settings switches in pages.
- v0.89.1: every item of both games tested (equip, the class / alignment
  / Strength rules, to hit, damage, AC, saves, stats, effects, use, fights;
  Curse 4069 checks, Pool 2738) plus the ITEMTEST characters themselves
  through Add Character (Curse 204, Pool 176 - each item readied alone,
  each usable one used, a fight with them all): fixed Pool's sword +3 vs
  undead and the Cloak of Elvenkind (both did nothing extra).
- 2026-10-12: Secret's files checked with the engine's readers: every DAX
  block decodes, 16 colours; the differences listed in the Project's
  claude/secret_facts.md.
- v0.89.0: Pool's items - its own item codes (generic effects, Ogre Power,
  the boulder, keyed swords), its item spells (0x17 higher: potions,
  wands, the javelin, the necklace now work), Enlarge / Strength / giant
  strength, Keoghtum's Ointment, the Manual of Bodily Health, the
  Spiritual Hammer's item, Strength / Charisma in Pool's files. The
  magic-user's spell pick at training was already compulsory (no Exit).
- 2026-10-12: README.md's board table has the S3 and C5 rows (after Tom's
  README edits); its Logs paragraph mentions Send Logs.
- v0.88.0: ESP32-S3 4.0" capacitive and ESP32-C5 2.8" resistive builds on
  the flasher (untested); Tom decided the C5 boards get a build.

- 2026-10-12: Tom decided the boards / games question (SPEC 5d); boards'
  facts in the Project (board_facts.md); the VGA games' own EGA modes
  checked (Darkness in DOSBox).
- 2026-10-12: DOSBox - the mountains in Pool's wilderness don't stop the
  party in the original (12 hours a step, as in the engine, which already
  matched): poolrad_overland_facts.md 7.4.
- 2026-10-12: the other games surveyed (Project: other_games_facts.md).
- v0.87.3: room for fighters joining mid-fight; Hit / Miss always sound.
- v0.87.2: flasks of oil burn.
- v0.87.0-v0.87.1: 4-bit screen (32 KB), lighter fights, heap budget.
- v0.86.0-v0.86.1: Send Logs, Logs in the Game menu, no Esc, memory recovery.
