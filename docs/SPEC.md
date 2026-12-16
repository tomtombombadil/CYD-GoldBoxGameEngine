# CYD BYOG Pool of Radiance Series Engine - Specification


**Names** (Tom, 2026-11-28): the engine's own map / party / battle panel is **the Enhanced Map/Party Display** ("Enhanced Map/Party Display
Features"); older lines below say "the Companion" for it. **The Gold Box Companion** (GBC) is SSI's / Steam's
companion program whose files the journals and icons are read from - always named in full or as GBC.
Play SSI's four "Pool of Radiance series" Gold Box games on ESP32 Cheap Yellow
Display boards, from the player's own copy of the games:

1. Pool of Radiance (1988)
2. Curse of the Azure Bonds (1989)
3. Secret of the Silver Blades (1990)
4. Pools of Darkness (1991)

## 1. Bring your own game

Names used throughout (Tom, 2026-10-06): **PoolRad**, **Curse**, **Secret**,
**Darkness**. The target files are the **GOG releases** (the DOS game files
inside the GOG install, and the PDFs that come with them).

- The firmware contains **no** game data, pictures, text or code from SSI.
- The player copies each game's whole GOG install folder, as it is, into
  `/GOLDBOX/` on a FAT32 microSD card: `/GOLDBOX/Curse of the Azure Bonds`
  and so on (Tom, 2026-10-09: what nearly everyone will do - the docs use
  the GOG names, not short DOS names). If the folder has no DAX files, the
  engine looks one folder down, then two (the Steam / SNEG releases:
  `/GOLDBOX/CURSE/GAME/CURSE`, the journal in `CURSE/Documentation/`).
  Their CURSE.CFG names the save folder `C:\CURSE\SAVE\` (DOSBox mounts
  `GAME` as C:), i.e. the game folder's own `SAVE`; since v0.71.1 the
  engine takes off the game folder's own name when the path as written
  isn't there (v0.70.0 looked for `GAME/CURSE/CURSE/SAVE`, so saved games
  weren't found and saving a character failed: "Couldn't write
  NAME.GUY"). A save folder missing from a copy is made when first
  written to. SNEG Pool of Radiance (POOL.CFG: `C:\POOLRAD\` then
  `C:\POOLRAD\SAVE\`) keeps its characters in `GAME/POOLRAD/SAVE`: Curse's
  Add Character -> Pool looks there when it exists (v0.71.2). (When Pool of
  Radiance itself is played: its save folder is the CFG's 4th line, not
  the first path line.)
- **GOG's Linux and Mac releases** (Tom, 2026-12-06: a Linux player's art wasn't
  found; v0.270.0, checked on PoolRad's installers): the Linux install folder
  (`~/GOG Games/<Game>/`, the installer's `data/noarch/`) holds `start.sh`,
  `data/<GAME>/` (the game), `docs/` (Adventurers Journal.pdf, Cluebook.pdf, Manual,
  Quick Reference Card) and `support/icon.png` (256 x 256); the Mac release is
  `<Game>.app` - copied as it is, a folder - with the game in
  `Contents/Resources/game/<GAME>`, its PDFs in `Contents/Resources/game/` and its icon
  `Contents/Resources/app.icns` (PNGs; the 256-wide taken). The scan
  (`game_find::mac_game_dir`, `look`) finds both; the icon search takes `icon.png` /
  `app.icns` after GOG's .ico (`icon::find` reads a plain PNG and an .icns); the
  journal is looked for in `docs/` and the .app's game folder too. A Mac's `._NAME`
  files on a FAT card are no game files. Clean Up keeps both icons and removes the
  installs' own DOSBox, launchers and libraries (`tidy.h`).
  `tools/devkit/src/find_check.cpp` shows what the scan makes of a card's folders.
- Folder names are free; the game is recognised from words in the name
  (`POOLRAD`, `Pool of Radiance`, `CURSE`, `AZURE`, `SILVER`, `BLADES`, `DARK...`) -
  `src/engine/games.*`. A folder with DAX files and no known name still shows up.
- The engine reads the files where they are; nothing is converted or copied off
  the card.

## 2. How the games run: reimplementation, not emulation

The DOS games need an 8086 PC with 640 KB of memory. A CYD has ~300 KB of RAM in
all and no PSRAM, so emulating DOS (as DOSBox does) is out. The engine is a
**reimplementation**: it reads the games' data files (pictures, maps, scripts,
monsters, items) and does what the original program did with them - like ScummVM
does for adventure games. The script language (ECL) carries most of each game's
story and logic, so one engine with per-game differences can run all four.

Reference for how the original program behaves: the C# reimplementation of
Curse of the Azure Bonds, [coab](https://github.com/simeonpilgrim/coab), and
published format notes. coab has **no license**: read it to learn formats and
rules, never copy its code (see CLAUDE.md, Licensing).

## 3. Hardware

Boards (from CYD-Classic-Games; landscape for this engine):

| Board | Panel | Landscape size | SD | Touch |
|---|---|---|---|---|
| 2.8" ESP32-2432S028, ILI9341 or ST7789 | 240x320 | 320x240 | VSPI 18/19/23/5 | XPT2046, **software SPI** on 25/32/39/33 (IRQ 36) |
| 3.2" ESP32-32E, ST7789 | 240x320 | 320x240 | VSPI | XPT2046 on the display's HSPI bus |
| 3.5" ESP32-32E, ST7796 | 320x480 | 480x320 | VSPI | XPT2046 on HSPI |
| 4.0" ESP32-32E, ST7796 | 320x480 | 480x320 | VSPI | XPT2046 on HSPI |

- The 2.8" board's touch chip and SD slot both need the VSPI controller, and
  LovyanGFX's touch driver only does hardware SPI. So the 2.8" reads touch by
  bit-banging (`src/boards/touch_xpt2046_soft.hpp`, an `lgfx::ITouch`, so
  calibration and rotation still work) and the SD card gets VSPI.
- Memory budget: one **64,000-byte canvas** (320x200 palette indexes, like the
  EGA/VGA screen) plus a 7.5 KB band buffer for converting it to panel colours
  (`src/ui/frame.*`). DAX blocks are **streamed** while decoding (`dax::RleReader`)
  so a picture never needs its whole block in RAM.
- Storage: huge_app partition table (3 MB app, ~900 KB LittleFS for settings,
  touch calibration and later saves). Game files only on SD.

## 4. Screen layout

The games draw a 320x200 screen. The canvas is presented:

- **320x240 panels**: 1:1 at the top; the 40 rows below are free for controls.
- **480x320 panels** (Tom, 2026-10-06): **1:1, never scaled**, with a
  **Gold Box Enhanced Map/Party Display panel** beside it and controls below. The 160x320 strip
  on the right holds the auto-map, party hit points and active spells; the
  320x120 area under the game screen holds the controls. The viewer's
  Settings -> "Asset Viewer: 1.5x" (v0.41.0; was "Game Screen", which Tom
  took for a play option that did nothing) scales only the asset viewer's
  pictures; the game screens stay 1:1. A scaled play screen (480x300, no
  Companion) is not planned unless Tom asks.
  **The panel's views** (Tom, 2026-11-01; `CYD_COMPANION_VIEWS`, section
  11): a tap on it cycles Map -> Party (icons, names, HP bars, effects)
  -> Battle (fights only: the whole battlefield as dots, walls grey,
  party green, enemies red); a fight starts on Battle. On 320x240 (and
  the 5.0" board) the Map key in a fight shows the Battle view over the
  game screen; the fight's key row has a Map key for it. Outside fights the
  Map key's page (Tom, 2026-11-14) is the map at 11 px a square in the
  corner, its legend under it, the Party view beside it (its icons and
  rows, 141 px wide). No view names over the panel (Tom, 2026-11-14); the
  party's names white for the chosen one, cyan for the rest (the
  originals'); secret doors cyan. A member's card (Tom, 2026-11-30): name
  and hit points, the classes and state under them, then the HP bar and an XP
  bar (the class nearest its next level, magenta when ready) at its foot.

### Controls (Tom, 2026-10-06; mockup `docs/controls-proposal.png`)

- **Tap what the game shows.** A menu word on the game screen ("AREA CAST
  VIEW ENCAMP ...") = pressing its key; a line in a list = choosing it (and
  Enter); a square on the combat map = stepping / aiming toward it; "press
  any key" prompts = tap the game screen.
- **The movement keys on an overland** (Tom, 2026-11-22, v0.214.0; `play::move_keys`): drawn as they act -
    PoolRad's wilderness: the turn keys greyed, Turn Around a down arrow; Champions' / Death Knights' / the Dark
    Queen's: the turn keys diagonal arrows (north-west / north-east), Turn Around a down arrow; elsewhere as in 3D.
    Since v0.222.0 (Tom, 2026-11-27: "We should be able to use the Combat movement button layout"): on those
    overlands the fight's 8-way pad - 480x320 a 3 x 3 pad in the movement pad's place (no Select in its middle),
    320x240 / 5.0" the fight's row in keypad order (7 8 9 4 Menu-Keys 6 1 2 3, Map and Game beside it); each
    arrow a step that way (`play::overland_dir`, new in play.h - the PortMaster port keeps its D-pad); PoolRad's
    wilderness steps four ways only, its diagonals greyed (they do nothing). Darkness's overland turns: its keys stay.
- **Keys only for what isn't on screen**, changing with what the game does:
  - 320x240 (Walk Test): one row of 8 square keys (~37x34) under the game.
    Exploring: Side-step Left, Turn Left, Forward, Turn Right, Side-step
    Right, Turn Around (Tom, 2026-10-07: side-steps outside the turns), Esc,
    and an Enhanced Map/Party Display key (auto-map, journal, party on a full-screen page).
    Combat: the 8 direction arrows.
  - 480x320 (Tom, 2026-10-10, v0.50.0): the 320x120 area under the game
    holds two pads. The **movement pad**, 3 x 2 like a numeric keypad's top
    rows: Turn Left, Forward, Turn Right / Side-step Left, Turn Around,
    Side-step Right (Turn Around moved up between the side-steps). The
    **cursor pad**: Up, Left, Select, Right, Down (small words - v0.51.0,
    Tom: the movement keys keep their arrows, the cursor keys are told
    apart by small text) for the highlighted thing on the game screen -
    many of the games' menus are small to hit with a stylus. Up / Down move
    a list's highlight (the party menu's lines - highlighted once a cursor
    key is used -, the game's list menus, items, goods, spells, the party
    for a WHO pick or a trade, Modify's items; v0.52.0, Tom: the party
    list beside a menu line - exploring, camp, shop, magic, a spell's
    target, Alter -, as a tap on the line would); Left / Right move the menu
    line's (Up / Down too when there's no list; on the party menu, with no
    menu line, they pick the character; in Modify Character they change the
    value). Select = a tap on the highlighted thing (it lights up first, as
    taps do): the menu line's word, the list menu's line, the party menu's
    line, "press a key". **The highlight's rule, every game** (Tom,
    2026-10-24; features.h `CYD_MENU_HIGHLIGHT`; SPEC 12): a white box round
    the whole word (Treasures' own white letters not used), a menu starts
    on its first word (questions on their game's word), and after a pick
    the same menu or question shown again starts on the word picked last. Under the Enhanced Map/Party Display map, stacked: **Game** (was
    "Menu": the engine's Menu, renamed so it isn't confused with the cursor
    keys), **Look** (v0.86.0, Tom: no **Esc** in the game - a stray tap
    left it; Exit Game is in the Game menu only, as on 320x240; Game and
    Look share the height). The map is tighter: no "Map" heading, the
    area / script / map and position lines small at the top (for
    troubleshooting), one legend line under it. The Walk Test has the
    movement pad and Area / Next Map / Esc, no cursor pad.
  - 320x240 Play Test (Tom, 2026-10-10, v0.51.0: "automatic plus a
    switch"): one row of 9 keys (~31 px) that changes with the game. While
    the party can move (exploring a 3D area, or a fighter's Move / manual
    Aim in combat) it shows the **movement row**: the six movement arrows
    (Side-step Left, Turn Left, Forward, Turn Right, Side-step Right, Turn
    Around), **Menu Keys**, **Game**, **Map**. Otherwise (menus, lists,
    text, the party menu) the **cursor row** (order: Tom, v0.52.0): Up,
    Down, Select (two keys wide), Left, Right in small text, **Move Keys**,
    Game, Map (v0.66.1, Tom: every key's text small, Game and Map too;
    Select gives 8 px so the four direction keys are each 2 px wider and
    "Right" fits). Menu Keys / Move Keys swap the rows by hand; the swap lasts
    until the game changes between moving and not. **Esc** moved into the
    Game menu (v0.52.0, Tom): a key at the right of its tab bar - back to
    the game, then Esc (at the game's top level that leaves the Play Test,
    as the key did; later Exit Game - with the Quick tab on, 2026-11-09,
    a narrow key with its two words on two lines, both sizes, so seven
    tabs fit; the Quick tab is an engine page like Settings: section 11). Its slot went to **Map** (Claude's pick, Tom to
    confirm; SPEC's old plan of an Enhanced Map/Party Display key): the Companion's map
    (walls, gold doors, red locked doors, the party's arrow, the area /
    script / map lines) drawn over the game screen until the next tap; the
    game waits meanwhile. Look is on the game's menu line there. The Walk
    Test keeps its row of 8 (no cursor keys).
  - **The map on PoolRad's wilderness** (Tom, 2026-11-22, v0.213.0: "a
    representation of the travel-ability of the overland map ... the
    arrow where the party is and the barriers to their travel ... markers
    at the coordinates where the party can leave"; it showed the last 3D
    map before): `play::map()` gives a 16 x 16 window of the area the
    party is in (local x 0-15; 16 of its 36 rows - the window holds
    while the party walks inside it, so the arrow moves, and centres on
    it again when it comes within 3 rows of an edge, v0.213.1; each
    rebuild a new map pointer so every panel redraws), a wall on each side
    of a land square that a step can't cross - the sea, coast and lakes
    (the program's blocked bytes), the stinking river until the land is
    healed, the scripts' edges (no step north from row 2, west from x 2
    in area 25, east from x 15 in area 27; the seams are open)
    (`overland::onto` / `step_refused` - the step rule the engine moves
    by); `play::map_place(x, y)`: the area script's own special squares
    (towns' edges, camps, caves, boats - `ecl::find_places` finds its
    after-move loop, the tables read as its GET TABLEs read them), drawn as
    orange squares (`style::kPlace`), the legend "Place". Built on the heap
    (about 1.6 KB) only while the party is out there. Not yet: zoom /
    panning controls (Tom: if it's too small); the other games' overlands
    (Champions, Death Knights, Darkness, the Dark Queen - their scripts'
    blocking; Curse's travel map) still show the last 3D map.
  - **Right Hand / Left Hand** (Tom, 2026-11-06; Settings key, a board
    setting like Rotate 180, not in As Original; Settings `left_hand`,
    viewer.cpp `walk_key`): the keys move so the tapping hand covers less
    of the game. 320x240 / 5.0" rows, Right Hand (the default): cursor row
    Game, Map, Move Keys, Up, Down, Left, Right, Select; movement row
    Game, Map, Menu Keys, then the six arrows; fight row Game, (Map,) 7 8 9
    4 Select 6 1 2 3. Left Hand: the cursor row mirrored (Select, Left,
    Right, Up, Down, Move Keys, Map, Game), the movement and fight rows
    with Game / Map / Menu Keys moved to the right end. 480x320: Right Hand
    the movement (or fight) pad left, the cursor pad right; Left Hand
    swapped; the Enhanced Map/Party Display with Game / Look stays on the right. The Walk
    Test's 320x240 row stays as it is.
- **The Game key** (Tom, 2026-10-09; v0.16.0; called Menu until v0.50.0):
  the Play Test's key where the Walk Test has Area (320x240 row: 8th key;
  480x320: the first key under the map) opens the engine's own screen,
  tabbed along the top:
  **Journal** (the journal entries and tavern tales the game has mentioned
  so far, oldest first, the latest in gold - tap one to read it; kept for
  the session until saved games keep it) and **Journal PDF** (the book
  view). More tabs as the engine grows (party, settings ...). Back to Game
  at the bottom. Area itself is the first word of the game's exploring
  menu; a tap on the 3D view also switches between the 3D and Area views.
- **Side-steps** (Tom remembers them from the games). coab's Curse code only
  has forward, turn left / right and turn around on the arrow keys (numpad
  4 / 6 send the same keys as the arrows), so for Curse at least the engine
  adds them: one square left or right of the facing, without turning, with
  the same wall / door / event checks as a normal step into that square (as
  if the party turned, stepped and turned back). The step script sees the
  party facing the way it goes (facing and wall ahead); the facing is back
  before the move and the arrival script (SPEC 12). If a game has its own
  side-step, use its behaviour.
- Typed text (names, numbers): an on-screen keyboard until it's done.

## 5. File formats (status)

Checked against Tom's GOG files of all four games on 2026-10-06 with
`tools/dax_tool/dax_inspect` (every DAX file, every block). The games' files
stay in the session's scratch space, never in the repo.

| What | Where | Status |
|---|---|---|
| DAX archive: u16 index size, 9-byte entries (id, u32 offset, u16 unpacked, u16 packed), RLE blocks (control `c >= 0`: copy `c+1` bytes; `c < 0`: repeat next byte `-c` times) | `src/engine/dax.*` | **Confirmed**: every DAX file of all four games reads (3,661 blocks). |
| HLIB library (Dark Queen's .TLB / .GLB): "HLIB", u32 size, u16 count, u8 0, u8 flag (1 = entry 0 a directory of (u16 id, u16 entry)), 4-char kind (TILE / DATA / DIG4 / HLIB), count + 1 u32 offsets; pictures = nested TILE libraries (colours + parts); parts = 8-byte header + mode X planes / RLE (runs 257 - c) / sprite rows / EGA bit planes | `src/engine/hlib.*` | **Confirmed** 2026-10-24: every library of the GOG files opens, 2,496 parts decode (VGA kinds 10 / 11 / 12 / 15 / 17, EGA 00 / 01 / D2; 03 and 19 to do). Facts: the Project's claude/queen_facts.md. |
| EGA picture: u16 height, u16 width in 8-px columns, u16 x, u16 y, u8 frames, 8 unknown bytes, nibble-packed pixels (high first); the frames fill the block exactly | `src/engine/picture.*` | **Confirmed** on PoolRad (600), Curse (477), Secret (353): TITLE, BIGPIC, HEAD, BODY, CBODY, CHEAD, COMSPR, CPIC, SKY, 8X8D tile sets (70 tiles each), DUNGCOM / WILDCOM / RANDCOM, TILES. |
| EGA animation (PICn, FINALn, SPRITn): u8 frames, then per frame u32 delay, u16 height, u16 width cols, u16 x, u16 y, u8, 8 unknown bytes, packed pixels; PIC / FINAL frames after the first XORed with the first | `src/engine/picture.*` | **Confirmed** on PoolRad (183), Curse (102), Secret (72); frames checked by eye. SPRIT blocks = 3 frames: near / middle / far. |
| VGA picture (Darkness): u8 height, u8 width cols, u16 x, u16 y, u8 frames, u8, u8 first palette index, u8 count-1, palette (6-bit RGB), one EGA nibble per entry, 4 bytes, then 1 byte a pixel | `src/engine/picture.*` | **Confirmed** on 479 Darkness blocks: TITLE, BIGPIC, BACK, SKYGRND, CBODY, CHEAD, COMSPR, CPIC, DUNGCOM, WILDCOM, BORDERS, CURSOR. |
| VGA animations (Darkness PIC1, SPRIT1) and 8X8D1 tile sets | - | To do: header starts u16 height, u16 width cols, u16 x, u16 y, then a different layout. Darkness is last in the build order. |
| Font: block 201 of an 8X8D file (8X8D1 PoolRad / Curse, 8X8D5 Secret, 8X8D0 Darkness): 177 glyphs x 8 bytes, bit 7 = left pixel; glyph = upper-case ASCII mod 64, 64+ = symbols and frame bits. PoolRad, Curse, Secret identical; Darkness differs | `src/engine/font.*` | **v0.2.0**, checked on all four games' files; the viewer shows it as a glyph sheet + sample text. |
| Game program (START.EXE; Darkness GAME.EXE): Microsoft **EXEPACK** - MZ header, packed program, at CS:0 an 18-byte header (real IP, CS, mem start, size, SP, SS, dest len in paragraphs, skip len, "RB"); unpacked backwards from the end: command byte, length (high byte, low byte), 0xB0 fill (value byte) / 0xB2 copy, bit 0 = last; the bytes below the last output byte stay as they are | `src/engine/exepack.*` | **v0.3.0**: unpacks every Gold Box program Tom has (Curse, PoolRad, Secret, Darkness, Champions, Death Knights, Gateway, Treasures) identically to a reference unpacker. `read()` unpacks just a byte range straight from the file - no 60 KB buffer. Since 2026-10-24 Play reads the unpacked copy `_CYD/<folder>/PROGRAM.BIN` (5b) - a start read 1.7-9.1 MB of the program before. |
| Per-release program facts: file size + unpacked size identify the release; data segment base + table addresses | `src/engine/profile.*` | Curse GOG (`START.EXE` 57,789 bytes, 62,432 unpacked, DS at 0x48D0). Other games: their frame tables aren't where Curse keeps them (and don't match Curse's) - find them when each game's turn comes. |
| Screen frame: tiles = 8X8D1 block 202 (a picture block 8 high, 1 column, 40 frames; colour 13 not drawn); frame tile = 30 + table value, 3D-view frame tile = 20 + value. Tables (one byte a cell) in the program's data segment: top, bar, bottom (40), left, right (24), the explore screen's split column (17) and 3D-view frame (4 x 15), combat's three columns (23) | `src/engine/layout.*` | **v0.3.0** (Curse). Screens: outer border (rows 0-23, row 24 = menu line), + bar at row 16 (text screen), exploring (3D view cells 3-13, party right of column 16, text rows 17-22), combat (columns 0 / 22 / 39). The viewer's **Screen Test** draws them from Tom's own files. |
| Strings: Pascal strings (length byte + text) in the program's data (START.EXE, unpacked) and in GAME.OVR, a Turbo Pascal overlay file ("FBOV") whose procedures keep their string constants in their code segment | `src/engine/text.*` | **v0.4.0**: Curse's "Press any key to continue" read from START.EXE. Every string the engine will show comes from the player's files the same way (profile offsets). |
| Fixed screens printed by code (Curse credits): a run of 32-byte calls `B0 col 50 B0 row 50 B0 fg 50 B0 bg 50 8D 7E xx 16 57 BF <string offset> 0E 57 9A .... 9A ....` | `src/engine/printcalls.*` | **v0.4.0**: the 34 credit lines (text, row, column, colours) read from Tom's GAME.OVR; profile = where the run starts + its code segment base. |
| Title sequence (Curse): TITLE.DAX 1 at (0,0) 5 s; 2 at (0,0) + 3 at row 11 col 6, 10 s; 4 at row 11 col 0, 10 s; credits (outer frame + bars at rows 3 and 8), 10 s; a key skips each | `src/engine/profile.*` (steps), `src/game/look.cpp`, `src/game/play.cpp` | **v0.4.0**, in the Screen Test. **v0.53.0** (Tom: "like starting the game for real"): the Play Test opens with it (sound 0x0D with picture 4; a tap or key skips each wait), then a clear screen with the version line and its menu from the program ("Curse of the Azure Bonds v1.3 " Pascal string at image 0x06, "Play Demo" at 0x25); Play opens the party menu. The demo: v0.54.0 (roadmap 6). |
| Text window: printed a character at a time (game speed 4 = 12 ms) into a cell rectangle (text area rows 17-22 x cols 1-38; rows 21-22; combat panel rows 1-21 x cols 23-38); a word = punctuation + letters + punctuation + one space, wrapped whole if it (with its space) doesn't fit, longer-than-a-line words broken; leading spaces dropped after a wrap; area full = "Press any key to continue" (colour 13, row 24), clear, go on | `src/engine/text.*` | **v0.4.0** (behaviour from coab, own code). Touch: a tap = the key; a tap while printing finishes the page. |
| Combat screen: its frame ends at row 22; row 23 = a status line (range, "Spell: ...", "Item: ..."), row 24 = the menu as on every screen | `src/engine/layout.*` | Checked (coab). |
| Menu line (row 24): choices start at capitals / digits; prompt colour 13, key letters 15, the rest 10, the chosen word reversed (15 background) | `src/engine/text.*` | **v0.4.0**. Touch: tapping a word moves the highlight to it, shows it for 250 ms, then acts (its trailing space counts, so no gaps between targets; the tap area starts a row higher, at row 23 - Tom, v0.5.1). The chosen word stays chosen next time, as in the games. |
| Game icons: GOG's goggame-<id>.ico (ICONDIR) or goggame-<id>.dll (PE resources RT_GROUP_ICON 14 -> RT_ICON 3), copied by the player into the game's folder; images are DIBs (1/4/8/24/32 bit + mask) or PNG (GOG's 256 x 256, RGBA). The biggest is drawn, scaled down (alpha-weighted averaging) as big as the library page allows (~154 px on 320x240, ~194 px on 480x320; v0.7.1) | `src/engine/icon.*`, `png.*`, `inflate.*` (streaming, 32 KB window - based on CYD-Classic-Games' inflate) | **v0.6.0**: checked on the real goggame .ico / .dll of six games. START.EXE (DOS) has no icon; Support.ico is GOG's generic one, ignored. |
| GEO map block (1026 bytes): 2 bytes, then four 256-byte planes (a byte per square, x + y * 16): N / E wall types (nibbles), S / W wall types, a flags byte (>= 0x80 = under a roof: indoor sky colour), door states (2 bits per side: 0 solid, 1 open, 2 locked, 3 barred); wraps at the edges | `src/engine/geo.*` | **v0.7.0** (Curse). |
| WALLDEFn: n x 780 bytes = wall sets (5 pieces x 156 tile numbers in 10 groups: far front / sides, middle front / sides, near front / sides, far corner); a 2- or 3-part block fills the next sets too, its tiles are 8X8Dn blocks id*10+1.. (block 0 counting as 10: 101.. - Pool's loader, v0.104.2), and its later parts already number their tiles after the first's (every part moves by the first set's amount - v0.7.2 fix: shifting each part by its own set garbled Curse's area 5 / 6 walls); tile numbers 1-45 common (8X8D1 #203), 46-115 / 116-185 / 186-255 sets 1-3 (a set's own numbers stored as set 1's, moved up 70 / 140), 256+ frame tiles | `src/engine/view3d.*` | **v0.7.0** (Curse): drawn far to near like the games; sky (area colour; indoor black / outdoor light blue until area data is read), black line, ground (8), SKY #252 horizon; AREA map from frame tiles 260-275 + the party arrow 256-259. |
| ECL scripts: 2 header bytes; 5 entry points; opcode + operands (code, low, [high] / packed string); per-game opcode table (Curse's in the profile) | `src/engine/ecl.*` | **v0.7.0**: decoding + following jumps from the entry points; finds each area script's first LOAD FILES (GEO block) and LOAD PIECES (wall sets). Several scripts can load one GEO block with different sets (Curse area 2 GEO 1: script 1 loads set 3 = block 3, a set the walking scripts 2-4 don't use); the Walk Test keeps one entry per map with the sets most of its scripts load (tie: the later script) - right until scripts run (M4). PoolRad's scripts use other opcodes (its profile will need its own table). Running scripts = M4. |
| ECL script machine: 65 opcodes 0x00-0x40, packed text (3 bytes = four 6-bit characters). Memory: 0x4B00-0x4EFF area words (0x4BC5 map block, 0x4BC6-0x4BCC clock slots counting 10 / 10 / 6 / 24 / 30 / 12 / 256 - slot 1 minutes, 2 ten minutes, 3 hours; 0x4BE6 in a 3D area, 0x4BF0 / 1 last square, 0x4BF2 last script, 0x4BFB area view blocked, 0x4BFC game speed, 0x4BFD / E outdoor / indoor sky colour (index into the program's sky table, DS 0x6D9A), 0x4C00-0x4C20 the script's own variables), 0x7A00-0x7BFF a table, 0x7C00-0x7FFF game / character fields (0x7EC9 >= 0xFF: no move this step, 0x7ECA search flags, 0x7EE1 head picture, 0x7F12 area, 0x7F22 / 24 / 26 > 0x80 load wall set 1 / 2 / 3), 0x8000+ the script's bytes, 0xC04B-0xC04F party x, y, facing, wall ahead, roof flags. Compare flags in the order ==, !=, <, >, <=, >= (op1 vs op2). A step: the area script's entry 0 runs on the square the party is on, then the party moves (unless 0x7EC9 says not; a minute, ten when searching), then entry 1; NEWECL = the new script's entry 4 (first), then 0, then 1; a new game = ECL<start area> block <start script> (Curse: ECL2 #1) | `src/engine/ecl_vm.*`, `src/game/play.*` | **v0.8.0** (Curse): the viewer's **Play Test** runs a new game from the opening on Tom's files: text (word wrap, pages), menus on the menu line (tap a word), vertical list menus (tap a line), pictures (PIC / BIGPIC / HEAD + BODY), map + wall loading, the clock, NEWECL. Everything that needs a party (combat, treasure, checks, NPCs) is logged and passed over; v0.9.0: INPUT NUMBER / STRING typed on the menu line with an on-screen keyboard (320x240: letters over the top of the game screen, Del / Space / Enter under it; 480x320: letters under the game screen, Del / Space / Enter in the Enhanced Map/Party Display strip); event pictures (PIC<area>) animate while the game waits at a menu (frame delay x 0.1 s) and step a frame on CALL 6803 (+ the game's delay); the wilderness map (BIGPIC 0x79) gets the blinking square at the party's place (columns / rows read from the program: Curse DS 0x6D5A / 0x6D7A, 32 places, place number = script word 0x4CA1; not after event picture 0x50 was shown); area changes (SAVE area -> 0x7F12, NEWECL) load the new area's files, and leaving a big picture for a 3D area brings the exploring screen back. CALL addresses: 2E10 redraw, C01E step forward, 6803 picture frame. v0.9.2 (Tom's v0.8.0 report): CALL 2E10 draws the 3D view again (the event picture goes; CLEAR BOX keeps it); locked / barred doors stop the party with "Locked." on the menu line (v0.60.0, facts: the Project's claude/door_facts.md: "Locked. Bash Pick Knock Exit" - Bash while allowed, every member in party order by the Strength in use until one breaks it (the original's table; a not-pickable door is too strong below 18/91 and takes Bash away until a step); Pick with a thief whose level counts, each okay member's d100 against Open Locks, once until a step; Knock when someone has it memorized, which uses it up and lets the party through without opening the door; nothing but Exit to offer: no menu. Bash / Pick open both sides in the map in memory; the area reloaded locks them again. Success: a step (sound, a minute); either way the view is redrawn and the arrival script runs); encounters: SETUP MONSTER (sprite, max distance, picture) / APPROACH / ENCOUNTER MENU show the monsters' SPRIT<area> sprite in the 3D view (frame = distance 0-2 = open squares ahead up to the max; frame x / y + 3 cells; colour 0 see-through, 13 drawn black), then at distance 0 their picture (PIC, or HEAD + BODY when 0x7EE1 names a head) after the game's delay - not while the encounter menu is up; the encounter menu's texts by distance, Combat / Wait / Flee / Advance (Parlay when close or outdoors) and the script's result table (0 monsters flee, 1 combat, 2 party flees, 3 parlay; the party's speed is taken as 12 until there is a party). An instruction budget (50,000 a run) stops a script that never ends. v0.37.0 (facts in the Project's claude/ecl_stub_facts.md): **the scripts and the party** - the selected character's fields are read and now WRITTEN at 0x7C00-0x7FFF (the word is always stored; then money 0x7CBB copper / BD silver / BF electrum / C1 gold / C3 platinum, 0x7CB8 the control byte (over 0xB2: - 0x32), 0x7CF7 / F9, spell places 0x7C20-0x7C70 = record 0x1F-0x6F, 0x7D00 >= 0x80 out of action (0x87 stoned), 0x7D0C the side (0 / 0x80 the computer's / 0x81 the enemy's), 0x7CC9 the magic-user level + a human's old one past it); the string at 0x7C00 = the selected character's name (PRINT / SAVE of a string). **LOAD CHARACTER** n: member n & 0x7F selected (none: 0x7D00 reads 0 once); EXIT / PROGRAM put back the selection the run began with; + 0x80 after the script wrote 0 to 0x7C00 and 0x7D00: the member leaves the party. **WHO** "<prompt> Select" over the party list (a tap on a line, Select). **ROB** who (0 the selected, else all), % of the money (all seven kinds), item chance (heavy items cut it: over 255 - 90, over 24 - 50, and it stays cut). **DAMAGE** f, dice, sides, bonus, t: rolled once; f & 0x80: saves (bonus f & 0x1F, type t & 7; f & 0x40 everyone - 0x20 no save -, else t & 0x80 the selected - type t & 7 - 1, 0 no save -, else a random member; f & 0x10 hurts even when saved; no half damage), else f attacks on random members (d20 + t > the AC byte; 1 misses, 20 hits; damage rolled again each); dead members skipped; HP 0 unconscious, below dying, 10 below dead; "  NAME is hit FOR N points of Damage." / "  NAME dies. " a line each, then "press <enter>"; everyone down: "The entire party is killed!" and the party menu. **ADD NPC** id, morale: MON<area> block id (record, effects, items) joins at the end of the party (8 at most), selected, control byte 0x80 | morale / 2, its fight icon CPIC<area> block id. **DUMP**: the selected member leaves. **DESTROY ITEMS** type: everyone's items of that type. **FIND ITEM** (anyone carries the type) / **FIND SPECIAL** (the selected has the effect): == / !=. **SPELL** id: its place in the first member's memorized list holding it and the member (none: 0xFF, the last member). **PARTYSTRENGTH** (HP + 5 x AC over 0 + 5 x to-hit + 8 x magic-user + 4 x cleric levels) / 10 a member, a byte sum. **PARTY SURPRISE**: a ranger (class 4 / 10) in the party. **CHECKPARTY** as the game does it: 0 - anyone with effect op2; 0x80A4-0x80AB a thief skill, 0x809E movement: lowest, highest, average; anything else (Curse's one use) writes nothing. 0x7F3E follows the party's size. The encounter menu's Flee / the monsters' flight use the party's slowest / fastest movement. CALL B200 (a sound) passed over quietly. The machine's own words (encounter notes, DAMAGE's lines) come from GAME.OVR (profile script_words). v0.38.0: **PROGRAM 9** the camp (the script ends when the party breaks camp), **PROGRAM 3** the party killed (the party menu); v0.65.0: **PROGRAM 8** the game won (claude/curse_finish_facts.md 1: Curse's one use is after the last fight, ECL6 block 67): six pages of the end texts (GAME.OVR) in the text window, "Press any key to continue." after each but the 4th; PIC animations 0x4A and 0x4B played once with pages 2 and 3, PIC 0x4D drawn faded (each colour by the program's table, DS 0x0AAA) and held (10 - speed) x 2 x 0.25 s, then head and body 0x41 for page 5, BIGPIC 0x7A with fireworks (an approximation of the original's: rockets from (65, 65), trails, bursts of 3 x 40 sparks) until a key; then every member healed and up, the training mask 0xFF (everyone may train, free while the engine runs - not saved, as in the original), area word 0x3FA (vm 0x4CFD) 0xFF so Begin does nothing, and the party menu. Other PROGRAM values do nothing. **TREASURE 0x80 + n: n random items** (facts in the Project's claude/random_treasure_facts.md; `engine/treasure.*`): d100 1-60 a weapon or armour by a second d100 (1-47 / 50-59 that type - the heavy crossbow a shield -, 48-49 a shield, 60-90 a sword by d10: long 1-4, broad 5-7, bastard, short, two-handed; 91-94 arrows, 95-97 a ring of protection, 98-100 bracers), 61-85 a magic-user scroll, 86-92 a clerics', 93-98 d15: 1-9 a potion (d8 1-5 healing, 6-8 extra healing), 10 giant strength, 11-15 the wand of magic missiles, 99-100 a shield. Weapons and armour +1 (d20 1-14) / +2, never cursed, words 1-2 hidden until identified ("Long Sword" -> "Long Sword +1"; armour "Chain Mail +2"), weights and values per plus by type (profile), arrows / quarrels 10, darts 5; bracers AC 6 / AC 4; a javelin 1 in 5 of lightning. Scrolls: d3 spells, each a d5 band and a die (profile bands), 300 x band gold each. Potions, the wand and the javelin of lightning: the program's rows of ready-made items (DS 0x0830, 7 x 8 words: words, weight, value, effects), plus 1. |
| Characters (Curse): the game's own 422-byte record (.SAV in a saved game, .GUY), kept as read so saving writes it back unchanged: name (Pascal, 15), stats (current / full, Str Int Wis Dex Con Cha Str00) at 0x10, THAC0 0x73, race 0x74, class 0x75, age 0x76, HP max 0x78, saving throws 0xDF, hit dice 0xE5, thief skills 0xEA, control 0xF7 (>= 0x80 NPC), money 0xFB (7 x u16: copper, silver, electrum, gold, platinum, gems, jewellery), levels 0x109 (8 classes) and before a class change 0x111, sex 0x119, alignment 0x11B, experience 0x127, health 0x195, in the fights 0x196, side 0x197, AC 0x19A (shown 60 - it), HP 0x1A4, movement 0x1A5; items .SWG (63 bytes each, 16 max), effects .FX (9 bytes each) | `src/engine/party.*` | **v0.14.0**: read and checked on the GOG release's sample party (`SAVE/CHRDATA1-6.SAV`: Mathew, Mark, Travis, Ledera, Shara, Philippe). The scripts read the selected character at 0x7C00 + 0x15 (Int), 0x18 (Con), 0x72 race, 0x73 class, 0x9B, 0xA0, 0xA5-0xAC thief skills, 0xB8 control, 0xBB-0xC3 money, 0xC9 magic-user level, 0xD6 sex, 0xD8 alignment, 0xE4, 0xF7, 0xF9, 0x100 (1 in the fights, 0x80 not), 0x11B movement, 0x2B1 / 0x2B4 its place in the party, 0x2CF a charisma percentage (coab's list); party size = 0x7F3E. |
| Saved games (Curse): `SAVGAMA.DAT`-`SAVGAMJ.DAT` (13,149 bytes) in the save folder (`CURSE.CFG`'s path line, `C:\SAVE\` = the game folder's `SAVE`): game area; script memory 0x4B00-0x4EFF (0x800), 0x7C00-0x7FFF (0x800), 0x7A00-0x7BFF (0x400); the script (0x1E00); x, y, facing, wall ahead, roof; last / current game state; 3 x (WALLDEF block, set); party count; 8 x 41-byte character file names (`CHRDATA1`; + .SAV / .SWG / .FX) | `src/engine/savegame.*` | **v0.14.0**: GOG's `SAVE/SAVGAMA.DAT` is a new game in area 2 at 7,13 with the sample party (no script run yet: 0x4BF2 = 0). **v0.18.0 saving**: Save Current Game (party menu) and Camp -> Save: "Save Which Game: A B C D E F G H I J", "Saving...Please Wait"; the file as above (state 0 party menu / 2 camp, last state 4 in a 3D area / 3 outdoors; the wall sets as loaded, a multi-part block's later sets -1), then each character as CHRDAT<slot><n>.SAV (the record) / .SWG (items; removed when none) / .FX (effects; removed when none). A read-then-write of GOG's SAVGAMA.DAT gives the same bytes but for the unused ends of the name slots. The engine keeps the journal entries met beside it: `_CYD/<folder>/SAVGAM<slot>.JNL` (kind, number byte pairs). BEGIN marks the script as run (0x4BF2) after its first run, so a game saved after that resumes where it was. |
| Camp (Curse; the exploring menu's Encamp): "The party makes camp..." (1, 18, colour 10), "Camp: Save View Magic Rest Alter Fix Exit" (the words in START.EXE image 0xB00A, "Camp:" / the line in GAME.OVR 0x1B382 / 0x1B34E) | `src/game/play.*` | **v0.18.0**: Save, View, Exit (a tap on a character selects them). v0.28.0: **Magic** ("Cast Memorize Scribe Display Rest Exit", START.EXE 0xB033) - **Memorize**: "NAME's" + "Spells in Grimoire" (row 1, at the name's length + 4), the spells they know and can use (clerics Wis 9+, druid spells for rangers past 6th level, magic-users Int 9+) by level under "1st Level" headings (START.EXE 0xB480, colour 13 - the lists' heading colour, v0.29.0) from row 5 to 15, "NAME can memorize:" (row 19) and a row a kind ("    Cleric Spells:" with the spells still to choose at columns 20, 23 ...), "Choose Spell: Memorize Next Prev Exit"; leaving with spells chosen: "Spells to Memorize" and "Memorize these spells? Yes No" (No forgets them; already memorizing: "Memorize These Spells?"); "NAME is in no condition to memorize spells", "NAME cannot memorize any spells". The list in the record at 0x1E (84 spell numbers, + 0x80 while being memorized), hours before the first spell at 0x72 (engine/magic). **Rest** (camp and magic menu): "Rest Time:" (row 17) DD:HH:MM (the unit being set in colour 15), "Rest Days Hours Mins Add Subtract Exit"; the time the spells need (4 hours' start, 6 for spells past 2nd level, + 15 minutes a spell level, the longest in the party). Resting, five minutes a step: the clock, effects running out, a day heals everyone 1 HP ("The Whole Party Is Healed"), spells memorized one after another once the start has passed (3 steps a level; "NAME has memorized SPELL"), an encounter check every 0x7ED2 steps at 0x7ED3 % ("Your repose is suddenly interrupted!": the camp ends and the area's camp-interrupted script, entry 3, runs); a tap asks "Stop Resting? Yes No". Leaving the camp forgets spells not yet memorized. v0.29.0: **Cast** (the magic menu, and the exploring menu's Cast for a character who is okay): "NAME's Spells in Memory" (rows 5-22, the chosen line highlighted), "Choose Spell: Cast Next Prev Exit"; "NAME is in no condition to cast any spells", "NAME has no spells memorized" (and back). A spell for fights (the spell table's targets byte 0): its name (row 19), "can't be cast here..." (row 20), "Lose it? Yes No". Else "NAME casts" / the spell (rows 19-20) for the game's delay (speed x 100 ms; a tap moves on); a spell for one member: "Cast Spell on whom Select Exit" over the camp screen (tap a member; Exit keeps the spell); the spell leaves the caster's memory and what it did is said a line at a time ("NAME is Blessed", "NAME is fully healed" / "partially healed", "is Cured", "can see", "is unpoisoned", "is raised", "is un-cursed", "has an item un-cursed", "is unaffected"), then the list again. The spell table (16 bytes a spell in START.EXE's data segment: class, level, range, duration fixed + per level, targets 1 self / 2 a member / 4 the party, effect, when) gives the effect and how long it lasts (minutes: fixed + per level x the caster's level for the spell's kind; non-casters 6); what each spell does outside combat is the profile's camp table (engine/spells): effects (Bless, Prayer (side x 16 + level), Mirror Image (1d4 x 16 + level), Haste (the first `level` members; a slowed one is cured instead), protections, resistances, Shield, Invisibility, Detect ..., Find Traps, Read Magic, Minor Globe; the effect's data = the caster's level; a running one of the same kind gives way), cures of wounds (1d8, 2d8+1, 3d8+3; outside a fight the dying come round and the unconscious wake), Cure Blindness, Cure Disease (disease 0x22; weakness 0x2B with 0x2C and 0x1F; 0x32 with 0x39), Slow Poison (the poisoned: 1 HP at least, effect 0x16 with data 0xFF, the poison's harm 0x0F held 10 minutes), Neutralize Poison, Remove Curse (the curse effect, else the first cursed item comes off), Raise Dead (the dead or animated, Constitution left, not elves: 1 HP, a point of Constitution). Not in the engine yet (the spell stays in memory): Enlarge, Friends, Strength, Spiritual Hammer, Dispel Magic, Restoration, Fire Shield - they change ability scores, make weapons or need choices that come with combat. **Display**: each member's name (colour 11), their effects (colour 10: effects named after the first spell 1-56 that gives them, and the named ones in GAME.OVR - "Poisoned", "Regenerating" ...), " <No Spell Effects>", a page of rows 4-22, "Next Prev Exit". Effects run out as game time passes (walking 1 minute a step, searching 10, scripts' CLOCK, resting). v0.30.0: **Alter** ("Alter: Order Drop Speed Icon Pics Exit", START.EXE 0xB05C; words in GAME.OVR): Order - "Party Order: Select Exit" (tap a member), Select: "NAME has been selected" and "Party Order: Place Exit" - a tap on another line moves them there (the games: arrow keys), Place puts them down; Drop - "NAME will be gone", "Drop from party? Yes No": "NAME bids you farewell" (or "is dumped in a ditch" when they can't fight; gone, not saved), No: "Breathes A sigh of relief"; the last member: "quit TO DOS: Yes No" (Yes leaves the Play Test); Speed - "Game Speed = N (0=fastest 9=slowest)" (row 18), "Game Speed: Faster Slower Exit" (the area word 0x4BFC, saved with the game); Icon (combat icons) and Pics: to come. **Fix**: nothing lost, nothing happens; else the healers' (okay members') cure spells in memory and the cures they would memorize again (a day's slots of each cure's level) are rolled, a rest of 4 hours (6 for cures past 2nd level) + 15 minutes a spell level (the longest healer; shorter when the party lost less than the healers can heal - 27 a 1st-level healer, 34 / 78 past 2nd / at 5th level - divided by that ratio), then the rolled healing shared out in party order. Resting as Rest does (encounters, "Stop Resting?"); stopped or interrupted: no healing. v0.31.0: **Scribe** ("NAME is in no condition to scribe any scrolls"): "NAME's Spells on Scrolls" (rows 5-22; the scrolls they can read - identified, or Read Magic (effect 0x10) on them, or a cleric with a clerics' scroll, which makes them known), "Choose Spell: Scribe Next Prev Exit"; "You already know that spell", "You are already scibing that spell" (the game's spelling), "You can not scribe that spell." (no slots of its kind and level) on the menu line for the game's delay; leaving with spells marked: "Spells to Scribe" and "Scribe these spells? Yes No" (No forgets them; already scribing when it opens: "Scribe These Spells? Yes No" first, No forgets them and shows the scrolls); none: "NAME has no copyable scrolls". Scrolls are items of slots 11-13 (ITEMS file; 12 a clerics'), their spells in the item's effect bytes 0x3C-0x3E (+ 0x80 being scribed), the second name word counting them ("With 1 Spell" 0xD2 ...). The rest time counts the spells being scribed like those being memorized; resting scribes first ("NAME has scribed SPELL"): the spell into the spell book, off the scroll (its word one less; used up below "With 1 Spell": the scroll is gone). Leaving the camp forgets scribing not yet done. Still to come: magic resistance and the spells' workings in fights (M6). The games ask "Quit TO DOS" after a camp save; the Play Test doesn't (its Esc key leaves). |
| Combat (Curse): LOAD MONSTER (MON<area>CHA.DAX block = the monster's 0x1A6-byte record, the same layout as a character's; SPC = its 9-byte effects, ITM = its 63-byte items; copies of it - 0 = 1 - up to 63 monsters; CPIC<area> block = its icon, + 0x80 the attack frame), SURPRISE (two d6 against d + 2 - a and b + 2 - c; the fight's surprise word 0x7ECB: 2 our side, 4 the enemies), COMBAT with monsters. The battlefield: 50 x 25 squares of 24 x 24 pixels, a ground value each (the program's ground table, DS 0x26A4: move cost, eye height, obstacle height, picture); indoors drawn from the 3D map 6 squares east-west and 2 north-south of the party, slanted (a map square (dx, dy) = a block at (21 + 6dx + 5dy, 10 + 5dy): floor, wall strips, doors, corners by the sides' codes - 0 open, 1 wall, 3 door; tables and chairs in rooms), outdoors a random field by the place's terrain flags (DS 0x0354: a stream, trees and logs, ponds, rocks, grass); pictures DUNGCOM / WILDCOM block 1 and RANDCOM (table, chair, clouds, a body). Placement: the party at its square facing the enemies, the monsters the encounter's distance ahead (no further than the party sees) facing back; each side fills ranks of an 11 x 6 grid (DS 0x0310 shapes, 0x0300 / 0x0308 rank centres, 0x02EC formation facings, 0x02DC fallbacks behind and to the sides), half the side in the front rank; no room: a monster is out of the fight; a fallen party member leaves a body. The screen: the combat frame, a 7 x 7 view (pixel 8, 8), the view following the party's fighters (radius 2); the one whose turn it is on a grey box (COMSPR 0x19); party icons composed from CHEAD (head) over CBODY (body; + 0x40 normal size, + 0x80 attack), recoloured by the record's six colour bytes (0x145: defaults 1 2 3 4 6 7 -> low nibble, + 8 -> high nibble); monsters' CPIC icons (24 x 24 to 48 x 48); facing west-ish (4-7) mirrored; the right panel: name (11 ours, 14 the enemy, 12 down), "Hitpoints", "AC", the readied weapon, the status word when down; messages from row 10 ("NAME / Attacks / TARGET / Hitting for N points of damage" or "and Misses", "goes down" / "and is Dying" / "is killed"), a page for the game's delay x 2 (a tap skips nothing - pages and pictures keep the Speed setting's pace; it takes every party character off Quick, the one acting getting its menu when its pages are done - v0.195.1, Tom 2026-11-10); colours 0 and 8 swapped while fighting. Rounds: initiative d6 + Dex reaction (min 1; the surprised side -6, round 1 only; outside 0-20: 0), the highest acts first (ties: d100); movement points = movement x 2 (a straight step costs the ground's move cost x 2, a diagonal x 3); attacks a round from half attacks (record 0x11C / 0x11D: 3 = 1, 2, 1, 2 ...). The player's menu "Move View Aim Use Cast Turn Quick Done" (Move while points are left, Use with items, Cast with spells in memory and not hit this round, Turn for clerics): Move - "Move/Attack, Move Left = N", tap a square next to the fighter (or the pad: 8 N, 7 NW, 9 NE, 4 W, 6 E, 2 S) to step, into an enemy to attack, an ally asks "Attack Ally:" (Yes: NPCs on the party's side turn on it), the field's edge asks "Flee:" (faster than every enemy: "Got Away", even: d2, else "Escape is blocked"), "can't go there"; the menu line ends the move, Esc undoes it; leaving an enemy's side gives it its attacks (from behind), stepping next to a guard too. Aim - the fighters by distance, "Aim: Next Prev Manual Target Center Exit" ("Range = N" on row 23; Target when in reach: the weapon's range - 1, at least 1 - and in sight; a tap on someone picks them; Center puts the one aimed at - or Manual's square, empty or not - in the view's middle, and Manual's square keeps the view with it: v0.104.2), missiles use the readied arrows / quarrels or the thrown weapon. Done - "Guard Delay Quit Bandage Speed Exit" (Guard: the first enemy to step next to them is attacked; Delay: last this round; Bandage: the first dying party member stops bleeding; Speed: "GameSpeed (N) : Slower Faster Exit"). Quick: the computer plays them. Attacks: d20 (1 misses, 20 hits) + the to-hit value (0x199) + the side's bonus (0x7F70 / 0x7F71) + Bless 1 / Curse -1 >= the target's AC (0x19A; from behind 0x19B); damage: the slot's dice (slot 2 then 1; the weapon's large dice against large targets) + bonus; the target turns to face the attacker. Damage: HP 0 unconscious, -1 to -9 dying (bleeding a point a round, dead past 9), -10 dead (HP kept 0). The computer: keeps its target while it's in sight, else a random one in sight, else the nearest; attacks when next to an enemy, else steps toward it (straight, or up to 2 directions to either side, never further away), else guards. A round's end: a minute of game time, bleeding, "Your Teammate is Dying"; over when a side is gone or 15 rounds pass without an attack. The end: won / fled (any running and none standing) / lost (no one standing): result 0x7EC7 = 0 / 0x81 / 0x80 for the script, 0x7EC8 = the enemies out; experience = each beaten monster's 0x13E x its rolled HP (0x12C) + 0x13C, + the treasure's worth (gold worth + 250 a gem + 2200 a jewel, + 400 x plus a magic item) shared by those standing (+10% for a prime requisite over 15; multi-classes divided); the effects that end with a fight go (profile fight.ends); the running come back, the dying fall unconscious, the unconscious with HP stand; a flight leaves the fallen behind; a lost fight: "The monsters rejoice for the party has been destroyed" (the party is gone: the party menu). "The party has won." / "The party has fled." / "Each character receives N" / "experience points." / "press <enter>/<return> to continue". The treasure (the beaten monsters' coins and items, and what TREASURE set out; COMBAT with no monsters: "The party has found Treasure!"): "View Take Pool Share Exit" over the exploring screen ("View Take Pool Exit" with items only, "View Pool Exit" with nothing), Take: "Take: Money Items Exit", coins as in shops, items "Items: " ... "Take" (newest first; too heavy: "Overloaded"); Exit with treasure left: "There is still treasure left.  Do you want to go back and claim your treasure?" Yes No (what's left is lost). | `engine/combat.*`, `src/game/play_fight.inc` (part of play.cpp) | **v0.32.0** (rules learned from coab - facts in the Project's claude/combat_setup_facts.md and combat_rules_facts.md - checked against the program's tables). v0.33.0: **Cast** in fights - "NAME's Spells in Memory" (the list screen), a camp spell: "Camp Only Spell"; a casting time (spell table byte 12 / 3 > 0): "Begins Casting" - it goes off when their turn comes round again this round (their delay = that, or 1), lost if they're hurt first ("lost a spell"); then the targets by the spell's aim (byte 6: 0 themselves, 1-4 that many picked with Aim's Target - "Already been targeted" -, 8-14 an area of radius & 7 round a fighter or a square picked with Manual; 5 and 15 one), reach = fixed + per level x the caster's level (touch: 1), "Casts a Spell" with "Spell: NAME" on row 23, the spell out of memory, and what it did a page each: effects ("is Blessed" - Bless only on the caster's side, Curse only on the other -, protections, resistances, Shield, Invisibility, Mirror Image, Prayer - its side +1 to hit, the other -1 -, Haste - twice the moves and attacks, Slow half), wounds cured ("is fully healed" / "is partially healed"; the dying fall unconscious), damage ("takes N points of damage from Fire"; Magic Missile (level + 1) / 2 missiles of 1d4 + 1, Burning Hands the level, Shocking Grasp 1d8 + level, Fireball level d6, Flame Strike 6d8, Cause Wounds; touch spells must hit; a save as the table says - byte 8: 1 none, 2 half; saves d20 (1 fails, 20 saves) + the record's save bonus 0x186 >= the record's save 0xDF + type), Sleep (4d4 by Hit Dice - 1 a die up to 1, 2, 4, 6, then 10 for monsters / 20 - "falls asleep"), Hold Person (a save at -2 / -3 for one, -1 for two, 0 for more; "is held", "is Unaffected"). The asleep, paralysed, held and helpless (fight facts) don't act, and any blow kills: "NAME slays helpless TARGET with one cruel blow" (to -5). Protection from Evil / Good: evil / good attackers -2. Attacking makes the invisible seen; the computer doesn't pick invisible targets. Everyone's effects run a minute each round. **Turn** (clerics, once a fight): "NAME turns undead...", one d20, d12 undead at most, the weakest in sight first (record 0xE9), the program's table (DS 0x0369, [type x 10 + column]; columns: levels 1-8, 9-13, 14+): d20 >= |value| - positive "is turned" (it flees for the field's edge), else "Is destroyed" (and a few more may go); none: "Nothing Happens...". Fleeing monsters run off the field ("Got Away" / "Escape is blocked"). v0.34.0: **the computer's spells** (monsters and NPCs with spells in memory, once a turn before moving): d7 tries from priority 7 down, three random spells from memory each, a spell taken when its priority (spell table byte 13) is at least the try's; a cure only on themselves below half their HP; effects for themselves or their side only when they don't have them yet; against the enemy: a random visible one in reach and sight (bolts from it on, areas round it, one to four as the aim says) - an area with one of their own side in it only when that one would pass a save (+8 the party's side, -2 the monsters'); a casting time: "Begins Casting" and the stored targets when their turn comes back. **Lightning Bolt**: level d6 (save half) to everyone on a line of 7 squares from the target away from the caster (a wall stops it). **Stinking Cloud**: everyone round the square (radius 1): a save, or "chokes and gags from nausea" (helpless d4 + 1 rounds); saved: "starts to cough". Hold Monster, Slow ("is Slowed", the other side), Ray of Enfeeblement, Cause Blindness, Cause Disease (their effects). **Morale** (monsters and NPCs, once a turn): morale = (the control byte 0xF7 & 0x7F) x 2 (over 102: 0), Bless +5 / Curse -5; it breaks when the HP lost (%) is more, and their side's health (% of HP left, + the same) is under 100 - the script's morale word (0x7EC6) or they're on the party's side: "flees in panic" when no enemy is faster, else "Surrenders" with Int (0x13) over 5 (out of the fight, beaten). v0.35.0: **Use** in fights - the items screen ("Ready Use Drop Halve Join Exit"; Exit back to the fight menu; Ready / Drop / Halve / Join don't end the turn), Use as outside fights (below) but the spell goes off at once (no casting time), "NAME uses an item" with "Item:" + its name on row 23, aimed like a spell (since v0.221.14 every aim starts on the fighter itself, as the originals - DOSBox, Curse and Darkness), and the turn is over; Aim's Exit with nothing picked: "Abort Spell? Yes No" (Yes: "Spell Aborted", the use is gone and the turn over; No: aim again); a scroll the user can't read: "oops!" (the spell gone, the turn over). **The computer's items** (monsters, NPCs, Quick members; before their spells): d7 rounds from priority 7 down, their readied items that cast a spell (not scrolls) in order, judged by the spell table's line 0x17 back for spells past 0x38 (the games' way), the first with a use as for spells; a monster's item is its group's (a use off the shared pile). The items' own spells (the spell table's monster spells, 0x39-0x63): speed 0x39 (Haste, "is Speedy", 5d4 rounds), a lightning stroke 0x3C (1d6 + 20 along a line), paralysis 0x3D ("is paralyzed", 5d4 rounds), healing 0x3E / 0x63 (2d4 + 2, "is Healed"), the party invisible 0x3F (2d10 x 10 rounds), a fireball 0x40 (3, 5 or 7 d6), the wand's missile 0x41 (2d4 + 2); giant strength 0x3B, the protections 0x5F-0x61 and defoliation 0x62: v0.67.0. v0.36.0: **missiles for the computer** (monsters, NPCs, Quick members): not next to an enemy, with a readied missile weapon it can use now - a bow / crossbow (ITEMS flags 1 / 0x80) with its arrows / quarrels readied, a thrown weapon (flag 0x10: it goes with the throw), another with a range (a sling: nothing goes) - it shoots at its target when in reach (the range - 1) and sight, else at a random enemy there; one arrow / quarrel of the pile goes (a monster's: its group's pile). The player's Aim uses the same rule (no arrows readied: a bow reaches 1). v0.39.0: **backstabs** - a thief (record 0x10F) with no weapon or a club, dagger, broad / long / short sword, drow long sword (profile), straight behind a man-sized target that has already had an attack this round: the rear AC 4 worse, damage x ((thief level - 1) / 4 + 2), "-Backstabs-"; **sweeps** - a fighter (record 0x10B = their sweep level; once a round) with fewer attacks left than that, attacking an enemy under 1 Hit Die next to them while more such enemies are next to them than attacks left: "sweeps", one attack on each (the target first, up to the level), the turn over; **free attacks** only from an enemy that isn't held, sees the one stepping away, and hasn't acted yet this round, or hasn't been attacked, or has them in its front (facing +- 2). v0.41.0: **pictures in flight** (COMSPR: 0-2 an arrow up / slanted / across, 3 an axe, 4 a flask, 5 a spell, 6 lightning, 7 a rock, 8 a sling stone, 9 sparkles, 10 a burst, 11 the skull, 0x19 the box): a picture steps 8 pixels (a third of a square) at a time from the attacker toward the target along a straight line, stopping a step short (none next door), drawn over the field and the field put back each step; shots by the flying item's type (profile): pointed (darts, javelins, quarrels, spears, arrows) - one picture by direction (up / slanted / across, the attack picture the other way, mirrored to the west), 10 ms a step, the whistle (0x0C); spinning (hand axes, clubs, hammers - v0.78.0: type 20, as Curse's code tests; it was glaives) - the 4-picture cycle (ready, ready mirrored, attack mirrored, attack), 50 ms, sound 9; flasks - the same, 50 ms, sound 6; slings - the stone's 2 pictures, 10 ms, sound 6 (a sling readied wins over what it throws); the rest a rock, 20 ms, sound 9; a hit's blow (7) after the flight. A spell flies from the caster to the square aimed at (an area's centre) or its first target: picture 5 (lightning 6), the 4-picture cycle, 30 ms (lightning 50), with the spell's sound; a spell aimed at several picked one by one flies on to each (sound 2). **Magic hits**: damage from a spell - the burst (10) on the fighter's square, 4 pictures 70 ms each, sound 3; an effect taking hold ("is Blessed", "falls asleep", healed, "is turned") - sparkles (9), the game speed + 1 times round, sound 4. **The fallen** ("goes down", "is killed", destroyed undead): sound 5, their squares blink skull / box 9 times 10 ms apart, the skull staying until the page ends. A tap cuts the pictures short. **The computer's weapon** (Quick members and NPCs in the party; monsters keep theirs): once a turn after its spells, each weapon its classes can use rated dice x sides + 8 x plus + 2 x the type's damage bonus (> 0) + 2 x (attacks - 1) for a launcher + 3 one-handed (0 cursed, or past 3 hands); the best missile weapon when it rates over half the best melee one (which must beat the bare hands' dice), has what it shoots (readied arrows / quarrels; a sling or a thrown weapon: itself) and can be used now (thrown, or no enemy next to them), else the best melee weapon (none: bare hands); a cursed weapon stays; two hands put the shield away, free hands take the best shield (plus + 1); a bow held with an enemy next to them: another weapon and the turn is over. Fixed: party members whose head and body pictures are 0 (the GOG sample party) fought without icons (taken for NPCs). v0.43.0: **clouds that stay** (Stinking Cloud; coab's facts): the square aimed at and those east, south-east and south of it - each that can be entered - become cloud (ground 0x1E, the green cloud picture) for the caster's level in rounds, "Creates a noxious cloud" (GAME.OVR 0x30788); those in it, and anyone stepping in later, breathe it: a save against poison or "chokes and gags from nausea" (helpless d4 + 1 rounds; their turn ends), else "starts to cough"; the computer steps into one only after passing a test save; a cloud laid over another remembers the ground under both; when it runs out (a round's end): "The air clears a little..." (0x10AE9) on the menu line, the ground back (a fallen party member's body where one lies). v0.49.0: the coughing (those who saved: effect 0x1E for the round) - at their turn "is coughing" (GAME.OVR 0x106C3), no items and no spells that round (its AC 2 worse: v0.65.0). v0.44.0: **Charm Person** (coab's facts): a person only - humanoid (record 0x11A at most 1) and not large (0xDE at most 1), else "is unaffected" (GAME.OVR 0x2FECA); a save as the spell table says; "is charmed" (0x2FED8): the charm effect (0x0B; its data the caster's side << 7, their own << 6, 0x20, the level) for the table's time, they join the caster's side run by the computer (a charmed party member fights for the enemy) and drop their target; when it runs out they go back to their own side; party members are back on the party's side after the fight whatever happens. v0.46.0: **cones** (coab's facts; `combat::cone`): the line from the caster through the square aimed at, its steps repeated on to the cone's length (straight steps 2 half-squares, slanted 3), stopped by the field's edge and before a wall; everyone but the caster on the line to its end and - with more rays - on the lines to the end moved a square to the right (2 rays) and the left (3) of the line's last step, friends included. **Fear** (3 rays, 6 squares): a save against spells or "runs in terror" (GAME.OVR 0x32A7A; effect 0x8E for the table's time): they flee for the field's edge, a party member run by the computer meanwhile; when it's over they stop fleeing (and come back under the player). **Cone of Cold** (2 rays, (level + 1) / 2 squares): level d4 + level, a save as the table says ("from Acid": coab's damage type). v0.47.0: **Cloudkill** (coab's facts): the square aimed at and the 8 round it become poisonous cloud (ground 0x1C, the blue cloud picture) for the caster's level in rounds, "Creates a poisonous cloud" (GAME.OVR 0x32F30); those in it when it's laid, anyone stepping in, and everyone standing in it at each round's end: Hit Dice 0-4 die, 5 unless they save against poison at -4, 6 unless they save, 7 and up unaffected - "is Poisoned" (0x35E53), "is killed" (the skull); the computer never steps in below 7 Hit Dice; it clears like the stinking cloud. v0.48.0: **Charm Monsters**: as Charm Person but any creature, the spell table's number of targets (each picked; the spell flies on to each). v0.61.0: the monsters' special abilities (roadmap 6; the Project's claude/monster_fx_facts.md). **Magic-users stay back**: a computer-run fighter with magic-user levels and no armour readied doesn't step toward its enemies (it guards) - spells, items and shots as before. v0.65.0: the bolt's flight along its path and the coughing's AC. v0.66.0: **Detect** on the treasure screen (claude/curse_finish_facts.md 4): " Detect Exit" when items lie there and the one selected (in the fight's end, up) has Detect Magic memorized (spells 5, 0x0B, 0x4D - the first in the list's order); D casts it as in camp (out of memory, effect 5 on the caster for the spell table's time, "NAME casts" / the spell / "NAME is affected"); while anyone in the party has effect 5, item names everywhere get "* " first for magic (plus or save plus above 0, signed) and cursed items - nothing is identified. v0.67.0 (curse_finish_facts.md 10): **the items' own spells** everywhere - the Potion of Speed (0x39: a slowed one cured, else "is Speedy", 5d4), the Potion of Giant Strength (0x3B: effect 0x92 for d4 x 10 + 40, Strength 21 and "is stronger" when more than their own), the protection scrolls and the Potion of Invisibility (0x5F-0x61: the table's effect, nothing said), the Dust of Disappearance in camp too (0x3F, (d10 + 10) x 10), the Wand of Defoliation (0x62: a cone of 3 squares, 6d6 - plants all of it, the rest as when saved); the original's rolled times in camp (cause disease, speed, paralysis, giant strength, the party invisible, Neutralize Poison 1440); **Fire Shield in camp** ("flame type: Hot Cold", Esc: "Abort spell? Yes No" - Yes: the spell is gone) as in fights. v0.68.0 (a code review against the facts): **Mirror Image** works as the original's - only against spells at picked creatures (never weapons or areas): d(images + 1) over 1 takes an image ("lost an image"; the effect's whole data byte counts down); **Shield** AC 3 at worst, saves +1, Magic Missile stopped; **Prayer** +1 / -1 on saves; leaving a spell's aim (memorized or an item's) asks **"Abort Spell? Yes No"** (Yes: the spell is gone, the turn over); a spell begun last round is gone at the next round's start; **"Continue Battle: Yes No"** when no enemies are left and more than one stands (the party's turns go on, to bandage and heal); Guard, Bandage and Flee end the turn; a bow or crossbow can't strike ("Not with that weapon"), shoots only with ammunition and no enemy next to them; thrown weapons used up (daggers, spears, darts) land on the treasure (no experience for them); a tap during a Quick member's turn takes the party back (the original's Space); the pad moves Manual aim's square; confusion after the snakes and silence (the original's order); Sticks to Snakes counts at once; Dispel Magic on the animated dead makes them collapse, on a hold frees its victim; charmed / feared again keeps the first one's side / Quick; party members are on the party's side after every fight; invisible to animals hides from an animal's targeting; no enemy that can reach the fleer: away; items' effects can't be dispelled (data 0xFF), Remove Curse takes a cursed item's effect off too; a human past the old class: its THAC0, attacks and thief skills count; the Girdle of the Dwarves gives the dwarves' poison save bonus; AND / OR set the flags as the original (0 against the result). v0.68.1 (the game test, `tools/playsim/sweep.cpp`): ON GOTO / ON GOSUB tables longer than 22 entries jump right (the script ran off its end in two of the wilderness blocks); Exit on the treasure's item list goes back to the treasure (it opened a character sheet that couldn't be left after a fight); "Abort Spell?" No goes back to aiming (the menu came back but taps did nothing). v0.69.0 (the behaviour tests - `sweep.cpp`'s `behave` mode, about 6,400 checks of what each class, item, spell, monster ability, script instruction and save field does, against the original's listing and coab's facts; the facts in the Project's claude/behaviour_facts.md): **classes** - a magic-user / thief starts with 8,333 experience; a half-elf magic-user's limit by Intelligence; level 3 magic-users learn Charm Person, Human Change to magic-user gives four spells (Enlarge too); training makes up lost levels, keeps one under the level after next's figure and picks the class the original's way; a ranger past 8 gets a spell at any training; Restoration's own race limits; experience shared by those still in the fight (not the animated dead); the races' and rangers' effects in fights (Constitution save bonus, half-elves' 30% against sleep and charm, dwarves +1 against orcs, gnomes against their foes, giants -4 against dwarves and gnomes, rangers' level against giants); **items** - missile weapons' rate of fire (bows 2, darts 3, no more than the pile) and a missile a shot; thrown weapons that also strike land on the field (darts, javelins, flasks don't); the range penalty (AC +2 past a third, +5 past two thirds); Flame Tongue, Frost Brand and the Dragon Slayer's bonuses; the Cloak of Displacement (the first attack misses); the Ring of Invisibility (invisible at the start and after each round); large is size > 0x80; the Gloves of Thievery / Gauntlets of Dexterity thief skills; no free attack from the Dragon Slayer's or the Robe of Vermin's wearer; the Robe's miscast (a d2 of 1: nothing cast, the spell kept); the Berserker sword (computer-run, attacks the nearest other creature, friend or foe); **spells** - a dual-class human's old levels count for casting; Slow at most the caster's level of them, and it cures Haste ("is Cured"); Bless not on those next to an enemy; Fireball radius 2 outdoors; Sticks to Snakes' rounds; Ray of Enfeeblement (a quarter less damage); the druids' Detect Magic in fights; poison kills leave the poisoned effect (Slow / Neutralize Poison can bring them back); Prayer's 6 squares; Cause Disease's course (Strength -1 an hour, 1 HP every 10 minutes until cured); Haste ages a year once ("ages"); **combat** - monsters' values worked out at the fight's start as the original's (armed humanoids' damage, sane to-hit values); monsters ready their weapons (archers shoot); saves: a natural 1 fails even when immune, the byte sum compared unsigned; backstab's facing (the target turns after the attack is counted); Turn Undead's extra only for D*; sweeps by attack level, once a round; free and guard attacks with the attacks left; money's experience coin by coin; **events** - the surprise word (1 the party surprised, 2 the monsters; cleared at the fight's start; SURPRISE writes nowhere the scripts see); exits at the map's edge (0x7ED5); Look's search (0x7ECA = 1); "don't move" cleared before each key; fleeing by the slowest; rest encounters' step count kept; RETURN with nothing to return to; scripts reach the loaded monsters (the Thieves' Guild hideout's four allies). Saved games: every field the original keeps comes back (no changes needed). |
| Sound (Curse; facts in the Project's claude/sound_facts.md): the games' own driver in START.EXE (segment 0x699, image 0x6990): INT 8 reprogrammed to 236.69 Hz (5041 PIT clocks); each tick a byte-code player runs four voices for the PC speaker and four for the Tandy 1000's sound chip (SN76489-type at port C0h: three square-wave tones, a noise channel, 16 volume steps of 2 dB). A voice: wait, byte-code pointer, frequency, slide, output, volume, volume step, a modulation table (a sine; 512 random bytes - the speaker's "noise"), phase, step, depth, wrap, two loop counters; each tick volume += step, frequency += slide, output = frequency + table[phase] x depth / 256, then the byte code when the wait runs out (FF set a field - field 0: wait, 0 = the end; FE loop; FC / FB call / return; FD select a voice; FA clear; notes unused by Curse). PC speaker: the first voice sounding, a square wave at 1193182 / output Hz, on or off; Tandy: tone N = output >> 6 (3579545 / 32N Hz), attenuation (0xFFFF - volume) >> 12, the noise control rewritten every tick (its shift register starts over, as PC emulators of the chip run it). Per sound (the games' numbers, 2-0x0D) a start for each voice: PC table seg:04A2, Tandy seg:054A, 21 entries; a new sound replaces the one playing. CURSE.CFG's second line chose the device (T / P / else silent); GOG's set-up gives P and no Tandy chip. Where they play: 2 a spell (in a fight), 3 / 4 magic hits, 5 a death, 6 a sling / oil flask, 7 each hit, 8 Lightning Bolt, 9 all missed, 0x0A a step / a turn (in the 3D view and in fights; CALL B200), 0x0B Fireball (CALL B200 when the script set 0x03DE to 10), 0x0C a missile's flight, 0x0D the title. | `engine/sound.*`, `hal/audio.*` | **v0.40.0**: our own sequencer plays the player's byte code (read at the start of the Play Test: seg:04A2-12BA, 3.6 KB) and a synth makes 22,050 samples a second for the DAC (GPIO 26, DMA, the amplifier on only while it sounds; a ramp to and from the middle voltage against clicks; ~5 KB of RAM while it plays). Device and volume: Settings (Tandy the default). In fights each message page plays its sound as it shows (a hit, a miss, a missile's whistle on a shot's first page, a death, the spell's sound with its first result page); steps and turns in the 3D view and in fights; DAMAGE's "dies". v0.41.0: 3 / 4 with the magic-hit pictures, 5 for anyone falling (not only the dead), a shot's sound by what flies (0x0C, 6, 9). Not yet: the title (the Screen Test), cutting a sound short when the game loads a file (the originals do). |
| Party menu (the games' first screen): the outer frame, the party list (below), the menu a line each from row 12 (first letter colour 15 at column 2, the rest colour 10), "Choose a function " (colour 13) on the menu line; entries: a table of 12 x (string[40] + "on" byte) in START.EXE (Curse image 0xB133); Create / Add / Exit on from the start, Drop, Modify, View, Remove, Save, BEGIN with a party, Load without one, Train where the scripts offer training (0x7EA8 != 0), Human Change with training and a character who can change. Party list ("Name" at column 1 / 17, "AC  HP" at 33, row 2; a character a row from row 4; the selected name colour 15, others 11 (12 out of the fights, 14 the other side); AC right-aligned at 34 (a "-" before negative ones), HP at 38, colour 14 when below the most, else 10), strings in GAME.OVR (Curse 0x37E31 / 0x37E36; prompt 0x20111, "Load Which Game: " 0x1EE80) | `src/game/play.*`, `engine/profile.*` | **v0.14.0** (checked against the program's code). Taps: a menu line picks it, a character selects them (also on the exploring screen). Load Saved Game -> "Load Which Game: A B ..." (the slots found); BEGIN Adventuring -> the saved game's script again (its first run) or, when none ran yet, the area's start script, as the games do. BEGIN needs a party (v0.20.0; before that the Play Test began without one). (Save: v0.18.0, Create: v0.20.0, Modify: v0.42.0, Human Change: v0.45.0.) v0.27.0: **PROGRAM 0** (a script's party menu - the training halls) opens this menu in the game; BEGIN Adventuring goes back to the game screen and on with the script. **Train Character** (when 0x7EA8, the classes the hall trains, is set): "we only train conscious people" / "Training costs 1000 gp." / "We don't train that class here" / "Not Enough Experience" (on the menu line, the game's delay); else "NAME will become:" (row 4, column 4, the name in the party list's colour, the rest colour 10), "    a level 6 Paladin" (rows 5.., column 6; "and a level ..." after the first), "Do you wish to train? Yes No": "Congratulations...", 1000 gp paid, ONE class a session in Curse and Gateway (of those with the experience and the hall's training: the one whose next level needs the most; Game Fixes' Training Every Class, v0.211.11: every ready class) - every ready class in the other games (v0.211.10, their programs' own), its hit points rolled as in creation (engine/create: trainable, train_classes). v0.31.0: a magic-user's new level (or a ranger past 8th) brings a new spell: "NAME's Spells to Choose" (the spells of levels they have slots for, that they can use and don't know; rows 5-22), "Choose Spell: Learn Next Prev" (no Exit: one must be chosen), then "Congratulations...". After a message the party menu's own prompt comes back (it showed the last question before v0.31.0). Words: GAME.OVR 0x24C2E-0x24CDB. v0.42.0: **Modify Character** (rules learned from coab; `engine/create` can_modify / modify_stat / modify_hp / modify_done): only a character as made - experience 0, 8333, 12500 or 25000 and no former class - else "NAME can't be modified." (GAME.OVR 0x227F1); View Character's screen with the item being changed in colour 13 (a stat's value, the hit points, the name) and "Modify: Keep Exit" (0x22804 / 0x2280D). A tap on a stat, the hit points or the name picks it (the name again: the keyboard, "Character name:"); the keys' left / right arrows and turns take it down / up (the games' arrow keys), forward / turn around move to the item above / below. Stats: within the race's and sex's limits (the program's table), down no lower than the class's minimum (multi-class clerics' Wisdom 13); a fighter, ranger or paladin at Strength 18 goes on into 18/01 .. 18/00 (the race's and sex's top) and back down through it first. Hit points: from a point a hit die (with the Constitution adjustment) to every die at its highest (the class's dice, each class's Constitution bonus - fighters' extra from 17), averaged over the classes; Constitution keeps them in those bounds. Keep: the class values follow the stats (spell slots, thief skills, saves) and the rolled hit points (record 0x12C) are what's left after the Constitution bonus; Exit / Esc puts the character back as it was. v0.45.0: **Human Change** (coab's facts; `engine/create` can_change / change_classes / change_class): on the menu where training is offered, for a human with no former class; "Pick New Class" (GAME.OVR 0x3BB0D) over the classes they qualify for - the race's, not the present one, every stat the present class needs (a minimum of 9 or more) at 15 or more, every stat the new class needs at 17 or more, their alignment allowed - "Select ... Exit" (0x3BB2F); none: "NAME doesn't qualify." (0x3BB1C). Then experience 0, the present class's level kept as the former one, level 1 in the new class, the hit dice count kept (record 0xE6) and reset to 1, 2 half-attacks, spell counts and the memorized list cleared (a cleric: one first-level spell; a magic-user: detect magic, read magic, sleep - profile), the class values recomputed, items the new class can't use (not cursed) put away; "NAME is now a 1st level CLASS." (0x3BB36 / 0x3BB4B). Treasures' halls (v0.234.0, GAME.OVR 0x1DF29): "Pay N platinum for training? " (Yes first; 200 a class trained), the trainee pays, else "Who pays N pt? " over the party (Select a member with the platinum; Exit: no training). |
| Add / Remove / Drop (Curse): Add: "Add from where? Curse Pool Hillsfar Exit"; Curse lists the save folder's .GUY files (422 bytes, not NPCs, not in the party) by name, "Add a character: Add Next Prev Exit" from row 2, "* " before those added; rules: 6 player characters (8 in all), "paladins do not join with evil scum", "too many rangers in party" (3), "NAME will tolerate no evil!"; ends when the party is full. Remove: saves the character as NAME.GUY (the name without spaces / punctuation, 8 letters) + .SWG / .FX, "Overwrite NAME? Yes No" when one exists; an NPC is dropped instead. Drop: "Drop NAME forever? " then "Are you sure? " (Yes No, No first): their files go, "You dump NAME out back." (or "NAME bids you farewell." when in the fights); No: "NAME breathes a sigh of relief." (words GAME.OVR 0x23595-0x23617, 0x1C506, 0x2255C-0x225A5, "Yes No" 0x32BF0) | `src/game/play.*` | **v0.19.0**. Overwrite -> No: "New file name: " (v0.66.0, curse_finish_facts.md 6: up to 8, upper case, asked again while empty, Esc ends it as Enter does, the name typed not cleaned; that one there too: "Overwrite" again - no way back, as the original); Pool (Pool of Radiance characters): v0.56.0; Hillsfar: not supported (Tom). |
| View Character (Curse; from the party menu and the exploring menu's View): the outer frame; name (1, 1, the party list's colours; "(NPC)" after it); sex, race, "Age n" (row 3, colour 15, a space between); alignment (row 4), class (row 5); STR ... CHA (rows 7-12, colour 10) with the full value at column 5 (6 below 10) and "(nn)" / "(00)" for exceptional strength at column 7; coins from jewellery down to copper, those held, from row 7 (name right-aligned to column 19, amount at 21); "Level" (1, 15) with the levels joined by "/" at 7 (a former class only below the current level), "Exp n" at 17; row 17 "AC" (value at 4), "THAC0" (9; 60 - to-hit bonus at 15), "Encumbrance" (22; at 34); row 18 "HP" (at 4, yellow when hurt), "Damage" (8; dice "1d2+6" at 15), "Movement" (25; doubled when slowed, halved when hasted, at 34); "Status" (1, 22) and the health word at 8; menu line: what the character can do. Names: tables in START.EXE (Curse image 0xB898 classes, 27-byte slots x 18; 0xBA7E races 10 x 8; 0xBACE alignments 17 x 9; 0xBB67 sexes 7 x 2; 0xBB75 coins 11 x 7; 0xBBC2 health 13 x 9); words in GAME.OVR (0x27094 "(NPC)" ... 0x276E8 "Movement", 0x27BA8 "Exit") | `src/game/play.*`, `engine/party.*`, `engine/profile.*` | **v0.15.0** (layout read from the program's code). Weapon / armour lines (rows 20-21) need item names, and the menu offers only Exit until Items, Spells, Trade, Drop, Heal and Cure come. |
| Items (Curse): 63-byte records (characters' .SWG, ITEMn.DAX blocks = treasure / shop goods, MONnITM.DAX): type 0x2E, name words 0x2F-0x31 (word 3 first: "Long Sword", "+1", "Frost Brand"; 0 = none; hidden-word bits 0x35: 4 hides word 1, 2 word 2, 1 word 3 until identified), plus 0x32, plus vs saves 0x33, readied 0x34, cursed 0x36, weight 0x37, count 0x39 (printed first: "10 Arrows"), value 0x3A (gold), effects 0x3C-0x3E. Name words: 255 x 21-byte slots in START.EXE (Curse image 0xBC37 = word 1). An "s" goes on one word when there are 2+ (the games' rules; missiles take it on their name unless word 3 is 0x87 / 0xB1). ITEMS file: 2 bytes + 128 x 16 bytes per type: slot (0 weapon, 1 shield, 2 armour, 9 rings ...), hands, damage vs large, attacks, armour value (0x80 + AC points, absolute: plate 57 = AC 3; shield 0x81 = +1), damage vs man-sized, range, classes (& the character's class bits 0x12B), flags (1 arrows, 2 missile, 4 melee, 0x80 quarrels) | `src/engine/items.*` | **v0.17.0**: names checked against all of Curse's ITEM / MONnITM blocks ("Long Sword +3 Frost Brand", "Studded Leather Armor", "10 Arrows"). |
| Create New Character (Curse): "Pick Race" (dwarf, elf, gnome, half-elf, halfling, human - no half-orcs), "Pick Gender", "Pick Class" (the race's list, DS 0x3FFA: 14 bytes a race, count + classes), "Pick Alignment" (the class's list, DS 0x41DA: 10 bytes a class), each a list with "Select Exit" (heading colour 13); then the character screen and "Reroll stats? Yes No", "Character name: " (15 letters), "Save NAME? Yes No" -> NAME.GUY / .SWG / .FX in the save folder (Add Character to Party brings them in). The rules: defaults (base AC 50, THAC0 40, icon colours from DS 0x3EC3), the race's effects (con save, dwarf vs orcs / giants, gnome, elf sleep resistance, half-elf; paladin protection from evil, ranger vs giants), experience 25000 / 12500 / 8333 (one / two / three classes), age (DS 0x404E: 7 x (base, dice, sides) a race; multi-classes the dice's top), stats best of six 3d6+1, the age's effects (from the program's code: Str +1 -1 -2 -1, Int 0 +1 0 +1, Wis -1 +1 +1 +1, Dex 0 0 -2 -1, Con 0 -1 -1 -1 for each bracket past, DS 0x4124), the race / sex limits (DS 0x3F88), class minimums (DS 0x4174), Wis 13 for multi-class clerics, 18/xx strength for fighters, paladins, rangers; 300 platinum; hit points (better of two rolls, dice DS 0x822 / count 0x81A, the constitution adjustment, divided by the classes); first spells (clerics all of level 1, magic-users four); then training to the level the experience buys (DS 0x429B: 99 bytes a class - experience for levels 2-12, spell slots gained; race level limits). Class rules (THAC0 DS 0x3E3A, saves 0x45BE, thief skills 0x3EC0 / 0x3F20 / 0x3F33, spell slots, class flags 0x3EA2) checked against GOG's sample party | `engine/create.*`, `engine/classes.*`, `src/game/play.*` | **v0.20.0**. To come: the combat icon editor (with combat), Modify Character, Train, Human Change (they use the same rules). |
| Rules (Curse): what the games keep up to date - encumbrance (items x count + coins), hands in use, AC (dex bonus + shield + rings / protection + the best of base AC and armour; magic armour drops ring bonuses), movement (armour over 150 / 399 weight: 9 / 6, +3 when 9 or less; carrying over the strength allowance + 0x200 / 0x300 / 0x400: 9 / 6 / 3), to-hit (THAC0 field; strength with melee weapons or none, dexterity with missiles, the weapon's plus, arrows' / quarrels' plus, +1 for elves with bows, short and long swords), damage (the weapon's man-sized dice, its bonus, strength, plus), attack level; strength groups 18/01-18/00; money: copper 1, silver 10, electrum 100, gold 200, platinum 1000 copper (gems / jewellery not counted); paying makes change as the games do; can't carry: 16 items or weight over the allowance + 1500 | `src/engine/rules.*` | **v0.17.0** (coab's rules, own code): recalculating the GOG sample party gives exactly their stored values. |
| The shop (Curse): a script sets 0x7F6C = 1 (0x7EE2 = a temple), the price factor 0x7F6D (0x10 normal, 1 = 1/16 ... 0x80 = x8), CLEARMONSTERS, TREASURE (coins + an ITEMn block of goods), COMBAT with no monsters loaded -> the shop: the picture stays, the party list, "Buy View Pool Appraise Exit" (+ Take, Share with coins on the counter). Buy: the goods last first, "Items: " + name (21) + price (9) from row 1, the chosen line highlighted; "Buy Next Prev Exit"; the selected character pays (the pool when they can't), "Not enough Money." / "Overloaded" on the menu line for the game's delay. A character's items (View -> Items): "NAME's Items", a bar at row 2, "Ready Item", " Yes  " / " No   " + name from row 5; Ready checks the class, the slot ("already using ..."), the hands ("Your hands are full!") and curses ("It's Cursed") | `src/game/play.*` | **v0.17.0**: Buy, View, Items -> Ready, Exit (tap a line to choose it, then the menu word). v0.19.0: Pool (the player characters' coins on the counter) and Share (equal shares by coin kind from jewellery down, one more of the rest each, then whoever can still carry, 1500 + strength allowance; the rest stays); Exit with coins on the counter shares them out (the games' shopkeeper asks instead - to come). v0.25.0: the items menu as the games build it - Ready, Use (exploring / camp; magic items come with spells: "not in the engine yet"), Trade (player characters, not in shops: "Trade with Whom?" over the party list, Select Exit; too heavy / 16 items -> "Overloaded"), Drop ("Your X will be gone forever", "Drop It? Yes No"), Halve (fewer than 16 items; n -> n - n/2 and n/2, "Can't halve that"), Join (the same item's piles, 255 a pile), in shops Sell (half the value, piles of arrows / quarrels each, other piles count / 20; "I'll give you N gold pieces for your X", "Is It a Deal?", paid as N/5 platinum + the rest gold, "Overloaded.  Money will be put in pool." puts the platinum on the counter) and Id (200 gold from the character or the counter, "Not Enough Money"; "It looks like some sort of X" / "I can't tell anything new about your X"). Readied items: "Must be unreadied" (Trade / Drop / Sell), Use needs "Must be Readied". Words: GAME.OVR (profile item_words). v0.26.0: **Take** ("Select type of coin " over the kinds on the counter from row 2, "Select" (+ Exit, a convenience for touch); "How much X will you take? " typed on the keyboard; too heavy -> "Overloaded"); **Appraise** (NAME, "You have a fine collection of:" row 7, "3 Gems" / "1 piece of Jewelry" rows 9-10, "Appraise :   Gems  Jewelry Exit"; a gem's value by d100: 10 / 50 / 100 / 500 / 1000 / 5000 gp, a jewel's by d100 then a random amount; "The Gem is Valued at N gp." row 12, "You can : Sell Keep" (Sell alone when it can't be carried): Keep makes it an item (type 70, name word 0x65 gem / 0xD6 jewel), Sell gives N/5 platinum, too heavy -> the rest on the counter, "Overloaded.  Money will be put in Pool."; none -> "No Gems or Jewelry"); **leaving coins on the counter**: the shopkeeper's (priest's) words in the text area and Yes No: Yes stays, No leaves them behind (replaces v0.19.0's sharing out). **The temple** (a script sets 0x7EE2 = 1 then COMBAT with no monsters): the shop screen with "Heal View Pool Appraise Exit" (+ Take, Share); Heal: "NAME, how can we help you?" (row 1, colour 15), the ten cures from row 4 column 2, "Heal Exit"; a cure that does nothing for them: "NAME is not blind." etc. and "cast cure anyway: Yes No"; "<cure> will only cost N gold pieces." (rows 21-22, colour 10), "pay for cure Yes No" - the character pays, else the counter, else "Not enough money."; "NAME is cured." Cures (prices from the game's code): Cure Blindness 1000, Cure Disease 1000, Cure Light Wounds 100 (1d8), Cure Serious Wounds 350 (2d8+1), Cure Critical Wounds 600 (3d8+3), Heal 5000 (all but 1d4, and blindness, diseases, feeblemind), Neutralize Poison 1000, Raise Dead 5500 (1 HP; the Constitution / HP changes: to check), Remove Curse 3500 (the curse effect, else a cursed item comes off), Stone to Flesh 2000. The words are read from GAME.OVR when shown (profile shop_words). v0.35.0: **Use** (exploring, camp, fights - facts in the Project's claude/item_use_facts.md): not readied: "Must be Readied"; an item that casts a spell (not a scroll, the spell in its effect byte 0x3D & 0x7F, 0x3E under 0x80 - 0x80 and up works while readied instead; 0x3C its charges, 0: it never runs out): "NAME uses an item" and its name (rows 21-22) for the game's delay, then as the spell is cast ("Cast Spell on whom Select Exit", what it did), at the item's level (6; the items' own monster spells: the user's); a use goes off the item (one of a stack, else a charge; the last: gone). A scroll: "NAME's Spells on Scroll" (only one they can read - identified, Read Magic, a cleric with a clerics' scroll), "Choose Spell: Cast Next Prev Exit"; clerics and magic-users read either kind, thieves of 10th level 3 times in 4, else "NAME oops!"; the spell goes off the scroll (used up below "With 1 Spell"). A spell for fights: "That Item is a combat-only item...", "Use it? Yes No" (Yes: the use goes for nothing). Anything else: nothing. v0.39.0: items that work while readied (effect byte 0x3E 0x80 and up): 0x80 - the effect in 0x3D is theirs while it's readied (no time limit; gone when put away, robbed or destroyed); 0x84 - keyed to an alignment (0x3D & 0x0F): the wrong one takes 0x3D >> 4 damage and it won't stay readied. v0.66.0 (curse_finish_facts.md 5): the **Ring of Wizardry** (magic-user levels 1-3 doubled while readied - each ring; put away: the slots without it and the magic-user spells past them forgotten, the later first; class values recomputed double them again), the **thief-skill items** (Gauntlets of Dexterity: below 4th level the skills of 4th, else +10; Gloves of Thievery: skill 1 of 5th / skill 2 of 7th level, else +5 - the +5 carried on to the skills after). The stat items (girdles, ioun stones, gauntlets, the cursed ones) were already as the original. v0.67.0 (curse_finish_facts.md 10): a **change of Constitution in use** (the Girdle of the Dwarves, a Constitution ioun stone) rebuilds the hit points as the original - the rolled ones (0x12C) plus Constitution's per class and level (fighters, paladins, rangers 15-19 (Con - 14) a level, 20 five, 21-23 six, 24-25 seven; the rest 15 one, 16+ two; old levels too; a ranger who hasn't changed class one level more), shared by the classes; the current hit points move by as much; at 20 and up an effect heals 1 hit point each time 60 minutes (rounds in a fight) run out ("is fully healed" / "is partially healed"). |
| Monsters (MONnCHA: 285 B PoolRad, 422 B Curse, 439 B Secret, 510 B Darkness) | - | M6. Record sizes differ per game - per-game profiles. |

## 5b. The card scan (Tom, 2026-10-09)

- The card is scanned once: at the first boot with a card that has no
  saved library, and when the player taps Rescan Card. Boot otherwise loads
  `/GOLDBOX/_CYD/LIBRARY.BIN` (the list of games; its record size is
  checked, so a firmware with another layout scans again). The board never
  looks for changes on its own.
- Everything made from the player's files goes in `/GOLDBOX/_CYD/`:
  `SCAN.TXT` (the scan's list, readable on a PC: games, icons and journals
  found, what was made, problems), `LIBRARY.BIN`, and per game
  `_CYD/<folder>/`: `ICON<px>.BIN` (the GOG icon decoded once at the
  library's icon size: "ICN1", u16 w, u16 h, RGBA rows; a board with
  another screen size makes its own size when first shown), the journal
  entries (v0.12.0), `PROGRAM.BIN` (Tom, 2026-10-24: slow starts - the
  game program unpacked once, `exepack::write_copy`: "CYDXPK1", the
  program file's size and FNV-1a checksum, the image top byte first; the
  scan makes it, "Prepared the Curse program"; Play's start checks it
  against the program file and makes it again when missing or of another
  file - `play::prepare_program`; the program's facts are then read from
  it with one read each instead of a walk through the packed program;
  QEMU's 2.8" build: Play's start 7-35 s before, 0.6-1.6 s with the copy,
  2.2-2.5 s when Play makes it; the scan's step 0.7-2.5 s a game).
- The scan screen: header "Scanning Your Card", a scrolling list of what
  it does ("Searching for Gold Box games...", "Looking in CURSE..." ->
  "Found Curse of the Azure Bonds", "Found the Curse game icon", "Found the
  Curse of the Azure Bonds journal", "Prepared the Curse icon", ...), then
  "Done." - since v0.21.0 (Tom) the whole log then stays up ("Card Scan",
  scrolling, see 5c) until Continue, then the library.
- Journal PDFs: a .pdf with "journal" in its name in the game's folder (or
  the folder holding its game files).
- v0.19.1 (Tom: v0.19.0 restarted as the journals' processing began): the
  library is saved BEFORE the journals are made, so a restart there can't
  start a scan on every boot; a journal being read is marked by
  `_CYD/<folder>/JOURNAL.TRY` - a scan finding one left behind skips that
  journal (and says so), the next Rescan Card tries again; loop() runs
  with 16 KB of stack (the PDF / JPEG code runs deep under the viewer);
  the "Processing" line shows the free memory; a restart by a crash,
  watchdog or brownout is noted in `_CYD/RESTART.TXT`.

- **The games' music** (Tom, 2026-11-14; facts: the Project's
  claude/music_facts.md): the scan's last step renders each song of a
  game's MUSIC.DAX (MicroMagic's: Pools of Darkness 8 songs, Death Knights
  7, Gateway 1, Treasures 1) into `_CYD/<folder>/MUSIC<n>.WAV` (16-bit mono
  22,050 Hz since v0.198.0 - Tom: v0.197.0's 8-bit 11 kHz sounded poor; a
  card with the old files renders them again at the next start; trailing
  silence cut; "Rendering the Pools of Darkness music,
  song 3 of 8..."; game/music_make). How: the game's own music driver
  (MUSIC.DAX block 0) runs in the engine's x86 interpreter (`engine/x86.*`,
  own code; nothing of the games in the firmware - the driver is the
  player's file, run on the player's board), its AdLib writes go to an
  emulated YM3812 (ymfm, BSD-3 - `engine/opl.*`). Checked: the interpreter's
  writes equal Unicorn's on all 17 songs, and those equal the original's in
  DOSBox (986 notes, every register, timing within 1 ms -
  tools/devkit/music). A start whose card lacks a game's files renders them
  first ("Preparing Music", as the pictures). Play streams a file through a
  ring (`music::Stream`; the game's loop reads the card, the audio task
  plays: 16-bit to the I2S boards - `audio_play16`, a 64 KB ring in PSRAM -
  8-bit to the DAC boards' 8-bit output, a 16 KB ring) where the original plays the song: the title (song 1), a
  script's SOUND 0x80 + n (Gateway: CALL B200 with 0x03DE 0x80 + n); the
  same song isn't restarted, any sound effect stops it, leaving the title
  stops it (Darkness's GAME.EXE 5A0:0000 / 5A0:0031 / 0x1BC). Settings'
  **Music** key (On / Off, `Settings::music_off`).
  **The Gold Box Companion's music packs** (Tom, 2026-12-04; the PortMaster / Android front ends only, never
  the boards): `play::music_now()` - Titles (the title, or no party yet), Fight, Overland (PoolRad's
  wilderness, Darkness's / Krynn's / the Dark Queen's map screens, Gateway's wilderness, Treasures' overland),
  else Explore, with the area, the script block (the Companion's `area_NNN`) and a count of the fights won
  (a Victory track); `play::set_music_volume` - the songs' volume apart from the effects' (not called on the
  boards: one slider for both, as before). The playsim's MUSICLOG=1 prints music_now()'s changes.
  **The Dark Queen** (v0.199.0): its eight AdLib songs (DISK1's
  ADDQ1-3.XMI) played by Miles' AIL 2 driver (DISK1/ADLIB.ADV) with its
  timbres (DISK1/INSTR.AD), the driver run in the interpreter through the
  AIL API as DQK.EXE does (`music::render_ail`: describe, init, state
  table, timbre cache, register, the timbre requests filled from the
  library, start, then serve at the driver's 120 Hz until the sequence is
  done); song n = sound id 0x1F + n, its file and sequence from DQK.EXE's
  own tables (DS 0x1F21 / 0x1F31; profile `music_ail`); the title song 1,
  scripts' SOUND 0x20-0x27, the ending (PROGRAM 1 - DQK.EXE's switch 0x3290B:
  the FINAL pictures with sound 0x27) song 8. **Its ending's pictures**
  (v0.200.0; `Wait::Finale`, play.cpp `qf_*`, profile `finale` =
  kQueenFinal from tools/devkit/oracles/qfinal.py - the original's routine
  0x3878B run in Unicorn): the text box and button bar cleared, the strip
  under the picture marble, then FINAL.TLB's entries 1, 3, 2 at (8, 8),
  each frame its background (part 1) and one part over it, a wait 0.36 s
  (a tap or key ends the wait); the last frame stays, the script goes on.
  Checked in DOSBox (the original with its PROGRAM 9 case pointed at the
  ending, from the inn): the same frame at the same second, ~31 s. Checked: the interpreter's
  writes equal Unicorn's for all 8 (ail_log.py), and the title song's
  equal DOSBox's (1828 notes, every register).
  **Champions** (v0.199.0): its title tune - SOUND.DAX block 1 played by
  MIDI.DAX block 3 (the AdLib driver; the setup's type 2 + 1), called as
  START.EXE's sound unit does (image 0x661A-0x69BC: the driver at a
  paragraph, AH 1 = play CX:0, AH 0 a tick at PIT 0x5555, 54.6 Hz;
  `music::render_ea`, profile `music_ea`); 144 s, but the title's demo
  stops it (as the original: DOSBox, 626 notes identical then the demo).
  Checked: Unicorn equal (ealog.py) and DOSBox equal (timing within 2 ms).

## 5c. Settings and logs (Tom, 2026-10-09)

- **The menus since v0.209.0** (Tom, 2026-11-17 - his tree; it replaces the
  one Settings screen below, the Game menu's tabs and the game's page): the
  Game key in a game and Home's Settings open the same pages, up to 8 keys
  (2 x 4), Back bottom-left (Back to Game on the game's top page), page
  arrows bottom-right; each switch has its "?".
  - Top, in a game: Display, Audio, Game Play, Journal, Cheats, Quick
    Actions, System, Exit Game (one tap, no question). At Home: Display,
    Audio, Game Play, Cheats (its switches only), System.
  - Display: Brightness, Right Handed / Left Handed, Rotate 180, Invert
    Colors, Swap Red/Blue, Recalibrate Touch, Enhanced Map/Party Display Strip (5.0").
  - Audio: Game Sound, AdLib Music, Volume; in a game the effects to hear.
  - Game Play: Original Games (switch), Enhancements, AD&D 1E Rules, Game
    Fixes. Original Games on turns every Enhancement, AD&D 1E Rule, Game Fix
    and the cheats' switches off (the game's own font) and keeps the player's own
    set, given back when it goes off; any switch can still be turned on by
    itself meanwhile; the board's settings and the Cheats page's cheats are
    never touched.
  - Enhancements: Game Font, Show Rolls, Spell Areas, Enhanced Map/Party Display Views, Savegame Info,
    Auto Join Items, Keep Memorizing, Camp Fix, Coin Exchange, Flasks of
    Oil, Thrown Strength, Scroll Bundles, Cloud Placement, More Characters, Icon Portrait, Icon Gallery, Large Icon (320x240).
    (Scroll Bundles - Tom, 2026-11-28, `rules::kEnhBundles`: Secret's bundles
    in every other game (Tom, 2026-11-29: "for all games"); in the DAX games
    a bundle is its first scroll's record marked in its name bytes, saved as
    the record then its scrolls' - an original reading the file sees an empty
    scroll and the scrolls; off: kept, shown as that scroll. The Dark Queen
    (v0.240.0; claude/queen_bundle_facts.md): its program has Secret's
    bundles (type 0x49, its words 77 "Bundle of" / 39 "Scroll") but never
    makes one, and its loader drops every bundle it reads, scrolls and all
    (DOSBox) - so Join makes them only with the switch on, a save holds a
    bundle as its scrolls, plain records (0x08 / 0xC9 counting them; the
    original loads them as scrolls), and _CYD/<folder>/QBUNDLEx.TXT ("member
    record count" a line) which of them the engine puts back together as it
    loads; off: they load as scrolls. A character file (.QCH) keeps the
    scrolls only.)
    (Coin Exchange and Flasks of Oil - Tom, 2026-11-17: additions of ours,
    not 1E rules; the engine's `rules::enh` bits.)
  - AD&D 1E Rules (section 12): Magic Missile, Multi-Class Hit Points,
    Thrown Weapons, Magic Items (PoolRad's Flame Tongue only - oil is no
    magic item), Age with Time, Power Word Kill, Protection from Evil,
    Level Drain & Restoration, Raising the Dead.
  - Game Fixes: Every Game and one page a game (in a game: Every Game and
    that game's); each fix its own switch, on each page of a game it
    touches (`rules::fix_info`: names, games, help).
  - Journal: the entries met so far; Whole Journal (the book).
  - Cheats: Healer, Merchant, Sanctuary, Trainer, Character Editor; a
    second screen (page arrows) of switches - Max Hit Points, No Race
    Limits, Auto-Identify, Weak Enemies, Stacked AC Bonuses (Tom, 2026-11-30).
  - Quick Actions: its page, On / Off at the top (off: dimmed, the
    originals' Quick).
  - System: Rescan Card (in a game: leaves it first), Clean Up Game Files
    (v0.216.0, Tom 2026-11-24: each found game's folder loses what the engine
    never reads - DOSBox, the GOG installer / Galaxy files, Steam's launcher
    scripts and conf files, the Gold Box Companion's program and pictures, the
    DOS sound / video drivers and tools beside the game's program, the Dark
    Queen's music for other sound cards; kept: every file the engine reads,
    every save / character file, every SAVE* folder, every PDF, the game's
    icon, the Companion's Game.dat / JE_*.jpg, and any file it doesn't know
    (listed). The Launcher folder down to the box art. `game/tidy.*` (the
    rules in tidy.h), the report _CYD/CLEANUP.TXT; checked by test_platform
    and by every game's reads (tools/devkit/tidy_check.sh: the PC platform's
    FILELOG over an events sweep, the demo, fights and the music - no file
    read is on the list), Device Info (version,
    board, chip, screen, PSRAM, memory, each game's release - Steam / GOG /
    unknown), Card Log, Restart Log, Error Log, Memory Log, Send Logs.
  - Home: a tap on the game starts it; Rescan Card in System (an empty
    card's page: a tap scans). No game page, no Dev Tools, no Asset Viewer,
    no Cheats Tab / Menu Highlight / Readable Messages / Journal Pop-Up / Tap
    to Stop Demo switches (always on).
  - The settings file: SET2, 64 bytes (`settings.cpp`); a SET1 file is read
    into its first 15 bytes, its Game Fixes off = every fix off.

- **One Settings screen** (Tom, 2026-10-12, v0.91.0: "the chooser's
  settings and the game settings ... should be the same (except the game
  specific settings). A player playing a game should be able to adjust
  the brightness and volume, etc, as well as adjust the game tweaks"):
  Home's Settings, a game's page's Settings and the Game menu's
  **Settings** tab (was Options) are one screen with the same keys, 2 x 4
  a page with arrows bottom right: Brightness, Volume, Game Sound, Invert
  Colors, Swap Red/Blue, Rotate 180, Recalibrate Touch (resistive
  screens), Asset Viewer 1:1 / 1.5x (480x320, not in the game - the game
  is always 1:1), Logs (in the game: the Logs tab's screen), then the
  engine comforts (all games), then the game's own keys where a game is
  in hand - Game Fixes for a game with fixes (Pool) - and the version,
  board and memory lines. Every switch has its "?". Bottom: As Original /
  All On (the comforts), and Dev Tools (a game's page) or Back to Game (in
  the game). **Volume** (Tom, 2026-10-24): one key, no slider - the
  small "Volume" label at its top, "-" at the left, "+" at the right and
  the percentage between them (0-100% in 5% steps; a crossed speaker at
  0% = muted); a tap on the left half takes 5% off, on the right half
  adds 5%, the tap highlight rings the half tapped (`ui::key_zone`); a
  half-width **Mute** toggle at its right (on: no sound, the crossed
  speaker; off: the volume it had; + while muted un-mutes too). Stored in
  the 0-255 volume byte (each step the nearest byte, no drift) +
  `volume_muted` (settings.h `settings_volume_pct`). **Game Sound** (Tom,
  2026-10-24): one key naming the mode, a tap goes round them - Tandy, PC
  Speaker, and Darkness / Gateway / Treasures (`kSoundDarkness` 4 /
  `kSoundGateway` 5 / `kSoundTreasures` 6: that game's ZOUNDS.DAX
  recordings for the older games' effects; listed only with that game on
  the card; play's `lent_setup` / `play_lent`, the map `Clips::lent` -
  the Project's claude/recorded_sound_facts.md); in Darkness, Gateway and
  Treasures the key names the game itself, no going round. No Off (old
  files' Off reads as Tandy, muted). The Game menu's Sounds tab: Game
  Sound, then Volume + Mute on the freed width (two keys' worth). "?"
  help on both. The keys before v0.91.0, kept below for their history:
- Settings keys (2 columns; 3 rows on 320x240, 4 on 480x320; more than fit
  go on further pages, arrow keys bottom right): Brightness (a slider in
  one key's space, "Brightness nn%" in small text above it; tap a point or
  drag), Logs, Sound (v0.40.0: "Sound: Tandy" - the default -, "Sound: PC
  Speaker", "Sound: Off", a tap goes round them), Volume (a slider like
  Brightness), Invert Colors, Swap Red/Blue (red, green and blue blocks
  named in them, to see whether a swap is needed), Rotate 180, Recalibrate
  Touch, Asset Viewer 1.5x (480x320). Sound is Tandy from the start,
  speaker or not (Tom, v0.40.1: v0.40.0's first-start question "Is a
  speaker plugged in?" hung the 3.2" board and is gone). The bottom line: version, board,
  free memory, largest block, PSRAM ("no PSRAM" on all five boards).
- Logs: `_CYD/SCAN.TXT` (Card Scan), `_CYD/RESTART.TXT` (Restarts; since
  v0.103.1 a crash's line names where it happened - the task, the program
  counter and the backtrace from the core dump, for decoding with the
  build's .elf),
  `_CYD/ERRORS.TXT` (Errors: every error the Play Test showed, with the
  time since power-on) in a scrolling box: a tap in its top half goes up a
  page, bottom half down a page, dragging scrolls; long lines wrap; the
  last 32 KB of a longer file. They come off the board on the card, or
  by Send Logs (below).
- WiFi and emailing the logs were in v0.21.0 and taken out in v0.22.0
  (Tom): WiFi took ~23 KB of RAM for good, and the games need every KB.

**The memory log** (Tom, v0.85.7): Logs has a fourth tab, **Memory**
(`_CYD/MEMORY.TXT`; the session before as MEMORY.OLD). One line a moment
worth knowing - start-up, every screen change, each area's script, a
fight's start and end, saves and loads, every "not enough memory", a line
a minute while playing, and "LOW" when the largest free block drops under
24 KB: "[h:mm:ss] what: free N KB, largest block N KB, lowest N KB"
(largest block = the biggest single piece a load can get; lowest = the
least free memory since the board started).
v0.86.1 (Tom's 4.0" log: a fight left 24 KB, then 8 and 1 KB mid-fight;
sounds, spell names and pictures failed): a fight takes ~12 KB less (the
fighters as many as it has, the message pages' lines in one pool), its
magic tables go when it ends, and when a load would fail the engine first
drops what it can read again (the sound playing; while exploring, the
healing words and magic tables) - "made room for X: dropped Y" in the
log; while exploring with the largest block under 32 KB it does that by
itself every 5 s. A sound in a fight with under 10 KB in one piece is left
out ("a sound left out: memory low"); a sound or spell names that can't
get memory say so in the log instead of failing quietly.
v0.87.3 (Tom): a fight keeps room for 8 more fighters to join (summons,
allies arriving in stages - none in Curse or Pool, likely later); a fight
holds the sound output from start to end so Hit and Miss always play, and
outside fights a sound left out for memory is never Hit or Miss.
v0.87.0: the game screen's canvas is 4 bits a pixel (EGA's 16 colours) -
32 KB instead of 64 KB, the biggest single block the engine has; only the
Resource Test's 256-colour pictures switch it to a byte a pixel for as
long as they show. Checked: the playsim's snapshots of the title, demo,
walking, a fight with its pictures in flight, View, the icon editor, the
camp, Curse's ending and Pool's title / walking / wilderness are byte for
byte the same as with the 8-bit canvas.

**Send Logs** (Tom, 2026-10-12, v0.86.0: "a quick and easy way to send
logs", as in CYD-Classic-Games): a key at the Logs screen's header right.
It packs the newest lines of Errors, Memory, the session before's Memory,
Restarts and Card Scan (shares 25 / 25 / 20 / 10 / 20 %, what one doesn't
need goes to the next) under a header (board, firmware, memory now) into
one QR code: `engine/log_pack.*` (from CYD-Classic-Games: raw DEFLATE,
fixed Huffman, 4 KB window, then base43 - QR's alphanumeric set minus
space and %), the code = byte segment
`https://tomtombombadil.github.io/CYD-GoldBoxGameEngine/l/#` +
alphanumeric segment, ECC L, Nayuki's qrcodegen
(`engine/third_party/qrcodegen.*`, MIT). The code fills the screen's
height at the left (modules 2 px at least, a 3-module white edge: version
24 on 320x240 - about 5 KB of log text -, 34 on 480x320 - about 11 KB);
the most text that fits is found by trying (all of it, else a search).
Beside it: "Point your phone's camera at the QR code to get a link that
sends the logs to the developer." (Tom's words from Classic Games), how
much went in, Back. The page `web/l/index.html` unpacks it in the browser
(DecompressionStream "deflate-raw") and offers Email the Logs (mailto
cyd.classic.games.logs@gmail.com, subject from the Board / Firmware
lines), Copy, Download logs.txt, with a "what were you doing" box. Its
buffers (about 25 KB + DEFLATE's 16 KB) are on the heap only while it
packs; the code itself (~1.6 / 2.9 KB) while it's shown. A Send Logs line
goes in the memory log.

**Logs in the game** (Tom, 2026-10-12, v0.86.0): the Game menu has a
fifth tab, **Logs** (the tabs now in the small text), opening the Logs
screen (Errors first) with Send Logs; its Back returns to the Game menu.
While it's open the game screen waits on the card (`frame::park`, as for
the journal book), so the logs and the QR code get its memory. A log that
can't get the memory says "Not enough memory to show this log."

## 5d. Boards and games (Tom, 2026-10-12)

- **Classic CYD boards** (ESP32, no PSRAM - the five boards now): the
  original series complete and playable - Pool, Curse, Secret, Darkness.
  Darkness (and Treasures, later) in **their own EGA mode**: their setup
  offers EGA / Tandy / VGA, and the original in EGA shows the same VGA
  pictures in 16 dithered colours (checked in DOSBox) - the engine does
  what that mode does. Unlimited Adventures: on no board (Tom, 2026-10-24; the scan passes it over). Dark Queen
  (Tom, 2026-10-12): to be tried in its own EGA mode (an install choice).
- **ESP32-S3 / ESP32-C5 boards with PSRAM (v0.88.0, untested until Tom
  runs them)**: the 4.0" ST7796 480x320 capacitive S3 board
  (`cyd40s3_st7796_cap`: ESP32-S3R8, 8 MB PSRAM; FT6336 touch - no
  calibration, Settings has no Recalibrate Touch; SD/MMC 4-bit card;
  sound by I2S to its ES8311 codec + amplifier, enable GPIO 1) and the
  2.8" ST7789 resistive C5 board (`cyd28c5_st7789_res`: ESP32-C5, 8 MB
  PSRAM; display, touch and card share one SPI bus; sound as I2S PDM on
  GPIO 26 into the amplifier's filter - the C5 has no DAC). Blocks over
  4 KB go to PSRAM by themselves (Arduino's malloc); the VGA games run
  there in 256 colours (the 8-bit canvas - Pools of Darkness since this
  branch: `BOARD_PSRAM` in board_select.h, `plat::vga_screen()`,
  `play::canvas_depth`; 6d). Flasher entries carry the chip (ESP Web
  Tools' chipFamily).
- **The 5.0" 800x480 IPS capacitive S3 board** (2026-10-30, untested;
  `cyd50s3_cap`, Freenove FNK0115Q - the Hosyond 5" thought the same
  board): ESP32-S3 N16R8, RGB parallel panel (no controller; LovyanGFX
  Bus_RGB, frame buffer in PSRAM), GT911 touch, SD over SPI, NS4168 I2S
  amplifier (`BOARD_AUDIO_I2S`), CH340C serial. The engine sees a
  **320x240 display** (the 2.8" layout): `board5::Panel_Double` keeps
  the 320x240 picture in PSRAM (LovyanGFX's frame-buffer panel does the
  drawing) and copies each draw's changed rectangle 2x2 into the panel's
  buffer, centred - 640x480 with 80 px black bars (Tom's choice). Touch
  back: (x - 80) / 2, y / 2, the bars ignored. Invert / Swap Red/Blue
  are done in the copy; Rotate 180 as everywhere. **Enhanced Map/Party Display Strip**
  (Tom, 2026-11-10; Settings key, on by default, `Settings::no_strip`,
  `BOARD_SIDE_STRIP`): the 640x480 against the left edge (as the player
  sees it - Rotate 180 puts it at the panel's right) and a 160 x 480
  strip beside it, drawn 1:1 into an LGFX_Sprite in PSRAM (`strip()`,
  shown with `strip_show`; viewer.cpp `strip_update`, Play only): the
  Party view at the top (y 0-218, room for 8), the map or (in a fight,
  Enhanced Map/Party Display Views on) the Battle view in y 220-377, the rows under it
  kept for Enhanced Map/Party Display buttons to come. Touches in the strip are dropped
  for now (as the bars').
- Board facts: the Project's claude/board_facts.md, claude/board_5inch_facts.md
  (+ _2); the games' needs: claude/other_games_facts.md.

## 6. Milestones

1. **Library and asset viewer** (v0.1.0, this build). Finds the games on the
   card, lists DAX files and blocks, draws EGA pictures (all frames), hex-dumps
   the rest. Proves: SD on every board (incl. the 2.8" with software touch),
   the DAX and picture decoders on Tom's real files, 1:1 vs 1.5x on 480x320.
   Box art (Tom, 2026-10-12, v0.102.0): with the Steam / SNEG Launcher
   folder on the card (/GOLDBOX/Launcher), a game's page shows its box art
   (`Launcher/Sprites/Backgrounds/Back-NNN.jpg`) filling the card, the
   name centred over it; made once by the scan at the page's size, as the
   icons (`engine/jpeg_thumb.*`: the progressive JPEGs read at 1/4 size from
   their DC and first luma AC scans - a block's four 4 x 4 quarters come
   from coefficients 0, 1, 2 and 4; the chroma from its DC, blended; then
   scaled to cover the card). v0.103.0 (Tom's pick from mockups): the art
   full width, top-justified, under a header with Rescan / Settings (36 px
   on 320x240, 40 on 480x320); the page's left / right thirds page through
   the games round, the middle opens one; faint triangles at the sides.
   v0.103.1 (Tom, S3: the triangles came only with the picture): the
   triangles are drawn first; a picture file that can't be saved or read
   is noted in the Memory log. v0.103.2 (Tom: "They're to be made and
   saved to the SD card for near-instant access"): the page never makes a
   picture - the scan makes them, and a start whose card lacks this
   screen's (an older scan, a board of another size) makes the missing
   ones first ("Preparing Pictures", added to the scan log; a failure
   stays up as the scan log); a page without its file shows the name.
   The chooser (a game tapped in the library; Tom, 2026-10-10, v0.53.0):
   four big keys filling the screen under the title bar - **Resource
   Test** (the game's DAX files a page at a time, then their blocks: what
   the chooser used to show), **Screen Test**, **Walk Test**, **Play
   Test**, each with a small line under its name. A game the engine can't
   play yet shows a note and Resource Test only; .TLB / .GLB games the note.
   v0.72.0 (Tom, 2026-10-11: Curse playable): the game's page is two big
   keys, **Play** (the former Play Test) and **Settings**. Settings (one
   set for all games, saved with the engine's settings) holds the engine
   comforts' switches - Game Font (v0.73.0; Original / Clear / Darkness since v0.74.0, Clear Caps
   since v0.84.0), Icon Gallery, Large Icon, Journal Pop-Up, Tap to Stop Demo (v0.84.0; was Demo Tap
   Stops), More Characters, Icon Portrait (v0.84.0), Game Fixes (v0.90.0) - and Game Sound (Tandy /
   PC Speaker / Off; more than 8 keys: pages, arrows bottom right since v0.90.0), each
   key lit when on, with a circled "?" at its right (Tom, v0.84.0) that opens what the option does
   (the next tap closes it; Game Font's shows a line in each font, the player's own fonts read from
   the card); below them **As Original** (every comfort off, the AD&D 1E Rules and
   Max Hit Points too - the Cheats tab stays, Tom 2026-11-17; then the
   key reads All On) and **Dev Tools** (Resource Test, Screen Test, Walk
   Test; their Back returns there). The in-game Game menu's Options tab
   shows the same switches. v0.91.0 (Tom, 2026-10-12): **one Settings
   screen** everywhere - section 5c. A game the engine can't play yet: its note
   and Settings (its files under Dev Tools).
2. **The game's look**: its font (v0.2.0), screen frame (v0.3.0, Curse - the
   viewer's Screen Test), title sequence + credits, text windows and the menu
   line (v0.4.0). Done for Curse; the other games get theirs on their turn.
3. **3D view and walking**: GEO + WALLDEF + 8X8D drawing, turning and stepping by
   touch, auto-map. v0.7.0: the viewer's **Walk Test** (Curse) walks every 3D
   map the area scripts load, with the exploring keys, the AREA view and (on
   480x320) the Enhanced Map/Party Display map; walls and doors only, no events yet; locked doors let the party through
   with a note (Tom: for testing); tapping a square in the AREA view or on
   the Enhanced Map/Party Display map moves the party there (v0.7.3, Tom: to reach parts of a
   map cut off by walls).
4. **ECL script engine**: events, text, menus, pictures, area changes.
   v0.8.0: the viewer's **Play Test** (Curse) - a new game run by the game's
   own scripts from the opening: events as the party walks, text, menus,
   pictures, the clock. v0.9.0: the on-screen keyboard, animated event
   pictures, the wilderness map and travel between areas. Still to come:
   PoolRad's own opcode table; the rest needs a party (M5).
5. **Party**: characters (create / load), inventory, camp, shops.
   v0.14.0: the Play Test opens at the games' party menu (v0.53.0: after
   the title sequence, as the games do); Load Saved Game
   reads a saved game and its party (the GOG release's sample party), the
   party list on the menu and the exploring screen, the scripts see the
   selected character. v0.15.0: View Character. v0.17.0: items, the rules
   that follow them (AC, THAC0, damage, movement), the shop (buy, ready).
   v0.18.0: saving (Save Current Game, Camp -> Save) and loading back.
   v0.19.0: Add / Remove / Drop, Pool / Share in shops. v0.20.0: Create
   New Character (BEGIN now needs a party). v0.21.0: the save folder's
   paths fixed on the board (saves, characters), errors stay until tapped.
   v0.21.1: memory for the Play Test again (WiFi's static RAM had taken
   the room; the asset viewer's tables now live on the heap only on its
   screens, the Play Test's state is in smaller blocks). v0.22.0: WiFi /
   email out again, loop() back to 8 KB of stack (deep decoding on a stack
   of its own while it runs), 4 SD file slots: ~27 KB more free memory
   than v0.20.0. v0.25.0: the items menu (Use, Trade, Drop, Halve, Join,
   Sell / Id in shops). v0.26.0: the temple, Take, Appraise. v0.27.0:
   training halls. v0.28.0: camp Magic - Memorize - and Rest. v0.29.0:
   Cast (camp and exploring) and Display; effects run out with game time.
   v0.30.0: Alter (Order, Drop, Speed) and Fix. (v0.60.1: Encamp runs the
   area's before-camp script - entry 2 - first, as the games do.) v0.31.0: Scribe, and
   training's new magic-user spell. v0.37.0: the scripts and the party
   (LOAD CHARACTER, WHO, ROB, DAMAGE, ADD NPC, DUMP, DESTROY ITEMS, FIND
   ITEM / SPECIAL, SPELL, PARTYSTRENGTH, CHECKPARTY; character fields
   written). v0.38.0: random treasure items, PROGRAM 9 (camp) / 3.
   v0.39.0: items that work while readied (effects, alignment-keyed).
   v0.42.0: Modify Character. v0.45.0: Human Change. v0.54.0 (facts: the
   Project's claude/alter_icon_facts.md): Alter's **Icon** - the combat icon
   editor (also after the name in Create New Character): old / new icons
   ready and action on COMSPR 25, Parts (Head / Weapon) / 1st-color /
   2nd-color (Weapon Body Hair-or-Face Shield Arm Leg) / Size, Next Prev
   Keep Exit, "Is this icon ok?"; icons now merge head and body as the
   program does (where both have a colour, the two OR'd); **Pics** - Pics on
   / off and Animation on / off (area word 0x4BFF; Animation off: event
   pictures show their first frame only; Pics itself changes nothing in
   Curse). The **demo** (claude/demo_facts.md): Demo on the version line
   (or 30 s untouched; 10 s after a demo) runs ECL1 block 0x52 - area 1,
   speed 9, no party menu, the three NPCs it adds fight the dragons
   computer-run, key waits pass at once, no experience / treasure; an
   all-NPC party wins while one stands; PROGRAM 3 ends it, the title
   again. v0.64.0 (Tom): a tap or key stops it and the title comes back
   (the original's can't be stopped; switch `CYD_DEMO_TAP_STOPS`, section
   12). v0.56.0 (facts: claude/import_facts.md): Add Character ->
   **Pool** - Pool of Radiance characters (*.CHA, then *.SAV of exactly 285
   bytes, player characters) from Curse's save folder (as the original)
   AND from the player's own Pool of Radiance folder on the card (the
   engine's convenience: nothing to copy; Tom to confirm); a saved game's
   shows "NAME from saved game A". Converted as the original does: the
   fields Curse reads, stats held to the race / sex limits, Animate Dead
   out of the spell book, exactly 300 platinum, no items (Curse never
   reads Pool's .ITM), a NAME.CHA's racial effects from NAME.SPC (a saved
   game's are lost, as in the original), class values recomputed; levels
   and experience kept. The party's rules as for Curse characters, and the
   original's duplicate rule (same name and "mod id" 0x126). Hillsfar:
   not supported (Tom, 2026-10-10: not one of the engine's games) - the
   menu word stays, "Hillsfar characters can't be added." (v0.63.1). v0.58.0 (Tom - beyond the original, which lists only
   .GUY files): Add Character -> Curse also lists the members of saved
   games (CHRDAT<letter><n>.SAV, their .SWG items and .FX effects), shown
   as "NAME from saved game A" - so GOG's sample party can be added one by
   one; .GUY characters first by name, then game A, B ... in party order
   (48 lines at most). v0.59.0 (Tom): the icon editor's **big preview**
   (section 11's CYD_BIG_ICON_PREVIEW) and the Game menu's **Options** tab
   (320x240: Large Icons On / Off; its tabs read Journal, PDF, Sounds,
   Options). v0.57.0: **the stats as they stand** (`rules::stats`, run
   with every recalculation): from each stat's own value (0x10 + 2i; for
   18/xx 0x1D) to the one in use (0x11 + 2i; 0x1C) by readied items that
   work on stats (0x80 + code in the third effect byte: 5 giant strength
   18/00-24, 8 a stat + 1 under 18, 2 dexterity, 6 / 10 / 12 / 13 others) and
   effects (Strength, the giant strength potion, Enlarge, Friends - the
   original adds 2d4 to Charisma -, Feeblemind 3); camp spells **Enlarge**
   (18 to 22 by level), **Reduce**, **Friends**, **Strength** (d4 / d6 / d8 by
   class; fighters past 18 get 18/xx).
6. **Combat.** v0.32.0: monsters, the battlefield (indoors from the 3D map,
   outdoors random), placement, the combat screen and icons, rounds and
   initiative, the player's Move / View / Aim / Quick / Done, attacks and
   damage, dying and bleeding, the computer's turns, the end (experience,
   the result for the script, the treasure). v0.33.0: Cast and Turn in
   fights. v0.34.0: the computer's spells, morale and surrender, lightning
   bolts, stinking clouds. v0.35.0: Use (magic items and scrolls) in and
   out of fights, the computer's items. v0.36.0: the computer shoots and
   throws. v0.39.0: backstabs, sweeps, the free attacks' facing rule.
   v0.41.0: missiles and spells in flight, magic hits, the fallen's skull,
   the computer's weapon choice. v0.43.0: clouds that stay on the field.
   v0.44.0: Charm Person. v0.46.0: cones (Fear, Cone of Cold).
   v0.47.0: Cloudkill. v0.48.0: Charm Monsters, unarmoured magic-users
   staying back. v0.49.0: coughing in stinking clouds. v0.55.0 (facts:
   the Project's claude/spell_facts.md, checked against the original code
   where coab differs): Silence 15' (no spells or items for the silenced and
   those next to them, "is silenced" at their turn), Snake Charm, Cure
   Blindness, Bestow Curse (a touch; attacks and saves -4), Blink (attacks
   miss once it has acted), Poison, Sticks to Snakes (turns lost while the
   snakes outnumber its attacks), Slay Living, Entangle (outdoors; no
   moving, 24 rounds), Faerie Fire (the original's +2 to the stored AC),
   Invisibility to Animals (an animal's attacks -4), Fumble (the
   original's two saves), Ice Storm, Feeblemind; blinded fighters (attacks
   -4, easier to hit, saves -4); Cone of Cold is cold + magic (coab: acid);
   the hold spells take persons only (but Hold Monsters); Charm Monsters
   as the original (the last picked, non-persons and large ones
   unaffected). The group-by-size aim (Faerie Fire, Charm Monsters)
   is a radius of 1 for now (one by one since v0.65.0).
   v0.61.0 (facts: the Project's claude/monster_fx_facts.md, checked
   against the original code; `combat::MonFx` in the profile): **the
   monsters' special abilities.** After a hit: poison bites (a save or
   killed), the thri-kreen's paralysing bite (2d8 rounds), the dracolich's
   paralysing touch (the fight) and chill (2d8 cold + magic), Tyranthraxus'
   fire (2d10), the ankheg's acid bite (1d4), engulfing (both swings: held
   fast, suffocating after 2d4 turns; let go at the mound's next turn, as
   the original does), the owl bear's hug (a natural 18+: held fast); the
   salamander's heat (+1d6). Defences against blows: only magic weapons
   (the rakshasa: +1-2 half), +0 weapons useless unless a 4+ Hit Dice
   monster swings them, half damage, piercing weapons 1 (the vegepygmies;
   a bow's arrows count as not piercing, quarrels do), the blessed quarrel
   slays the rakshasa, missiles from a +0 weapon dodged / 60% dodged
   ("Avoids it"). The damage routine (spells, breath, specials): fire /
   cold / electricity immunity, lightning healing the shambling mound 8,
   fire / cold a save for none (else half), the efreet's -1 a die, resist
   fire / cold half and +3 on saves; magic resistance 50% / 15% by the
   caster's level, no magic at all, the minor globe (spells below level 4),
   sleep / charm / paralysis immunities, the elves' 90% against sleep and
   charm; poison / paralysis immunity (every such save made). The troll
   regenerates (3 a round, 3 rounds after it was hurt) and gets up again
   3d6 rounds after falling to anything but fire or acid ("stands up and
   grins"). Invisible from the start (Alias, Dracandros, Dragonbait: -4 to
   hit them, the computer can't pick them, attacking or casting shows
   them; seeing the invisible ignores it); protection from evil / good is
   +2 on saves against an evil / good one acting (the original's -2 to hit
   is lost before the roll - removed here too), Dragonbait's covers those
   next to it. The computer's special actions at the start of its step:
   the black dragon's acid breath (3 a fight, a line of 6, not over a
   friend; its maximum HP, a save for half), the dracolich's fire breath
   (3 lines of 9, friends or not), the hell hound's fire (7), Tyranthraxus'
   thrown lightning (the first 4 rounds: 16d6 to the one aimed at, a
   second 16d6 down the bolt), the giant slug's and the ankheg's acid
   spit, the hooded medusa's stone gaze (a readied mirror sends it back),
   the beholder's rays (disintegrate 2 squares, stone 3, death 4, wounds
   5) then Fear, Slow, Sleep. The held lose their turns at once. The
   original's quirks kept: the dracolich's paralysing gaze never fires,
   the owl bear never squeezes, Mogion's cloak does nothing. To come: the
   lightning's bounces off walls - done in v0.65.0.
   v0.65.0 (claude/curse_finish_facts.md): **Lightning Bolt as the
   original** - one roll for the one on the square aimed at and all on
   the path, each saving for half (electricity + magic); 7 squares
   whatever the level (the item's stroke 3, Tyranthraxus 10 with a second
   roll for the path); the bolt stops on each creature, ends at the field's
   edge, bounces off walls indoors only (back toward the caster; within 4
   squares of the caster the bounce costs 8 more, not for Tyranthraxus),
   the original's byte sums after a bounce (odd return lengths), anyone hit
   again on the way back - the caster too; its picture along each segment
   (`combat::bolt_path`, checked against a model of the original on 400
   random fields). **Coughing**: attacks on a coughing fighter use its rear
   AC 2 worse (worse than 10 becomes 10; a blind one's -4 lost - the
   original's). **Faerie Fire / Charm Monsters** pick one by one (no
   budget shown, as the original): Faerie Fire's budget the caster's level
   by size (1, 2 / 3 -> 2, 4), Charm Monsters 2d4 by Hit Dice (1, 2, 4, 8);
   picking ends once 2+ pass the budget; Exit / Esc casts with those picked
   (none: the spell is used up all the same); the computer picks at random,
   repeats lowering the budget.
   v0.62.0 (spell_facts.md 2): **Enlarge** in fights (Strength by level,
   only when more: "is stronger"), **Reduce** (a failed save takes Enlarge
   away; nothing said otherwise), **Remove Curse** in fights (Bestow Curse
   "is Cured" / "is un-cursed", else the first cursed item comes off: "has
   an item un-cursed"), **Confusion** (the first 2d8 in 3 squares, a save
   or "is confused" for 2 + level rounds; each turn d100: 1-10 "runs away"
   (afraid 10 rounds), 11-60 "is confused" (the turn lost), 61-80 "goes
   berserk" (a round on the side against the nearest creature), 81-100 "is
   enraged"; then a save at -2 ends it), **Dispel Evil** (the evil's
   attacks on the caster -7; its first slot's hits: "is dispelled" (gone)
   or "resists dispel evil"), **Fire Shield** ("flame type: Hot Cold",
   Esc: "Abort spell? Yes No"; the computer: d10 over 5 hot; hot "is
   protected", +2 on saves against cold, fire doubled when not saved; cold
   the other way round; both zap: one hitting it from next to it "gets
   zapped" for twice the blow, magic), **Dimension Door** (an empty
   square within 3 x level; a hug or engulfing lets go: "teleports"),
   **Dispel Magic** (the first one in the area: each effect but data 0xFF
   50% +5 a level the caster is above / -2 a level below it, a pass for
   each one in the area - the original's; "is affected"; the clouds next
   to the square aimed at likewise against their caster's level, a failed
   one resists from then on), the magic-users' Bestow Curse (no effect, as
   in the original).
   v0.63.0: **Slow Poison** in fights (the poisoned get back up with 1 HP:
   "is affected", "gets back up"; a hit point every 10 minutes, down to 1;
   when it runs out still poisoned: "dies from poison" - in fights and out
   of them, `rules::poison_clock`), **Spiritual Hammer** (fights and camp:
   the hammer - type 20, words "Hammer" "Spiritual", +1 - in hand while
   the effect lasts, back each round if dropped, "Gains an item"; gone when
   it ends), **Animate Dead** (the computer's, from items / monsters: up to
   its level of the dead - characters, not monsters - back up on its side,
   undead, no spells, movement 6: "gets back up" / "stands up and grins",
   "is animated"; after the fight they collapse, dead, on their own side
   again), **Restoration** (fights and camp: a lost level back - the hit
   points lost with the levels shared by them, the lowest class that may
   rise up one: "is restored"), **Dispel Magic** in camp.
7. **All four games**: the per-game differences (PoD's VGA graphics), party
   transfer between games.

Order of the games (Tom, 2026-10-06): **Curse of the Azure Bonds first** - its
engine is the best documented (coab), and most of that work carries over -
then **Pool of Radiance**, then Secret of the Silver Blades and Pools of
Darkness. Milestones 2-6 are built against Azure Bonds' files.
8. **Sound and companion features** (auto-map panel, journal entry lookup,
   rest-until-healed, re-memorise spells - as options). v0.40.0: the
   games' sound effects (Curse), Tandy 1000 (default) or PC speaker; the
   Engine Menu's Sounds tab plays each to compare (with Tandy / PC
   Speaker keys and a Volume slider). v0.40.1: no first-start speaker
   question (Tandy from the start), about 2.5x louder (Tandy 5x). v0.40.2 (Tom: Tandy barely
   audible at 100%): the speaker's square wave at the DAC's full swing; the
   chip's voices at full scale with 1.2 dB volume steps (not 2 dB: fades stay
   audible), 2x gain into a soft limiter - Tandy now about as loud as the
   speaker (rms ~85-120 of 127; v0.40.1 ~40-60). Louder than this needs a
   bigger speaker or amplifier. Later games' AdLib /
   Sound Blaster: when we get there.

## 6b. Pool of Radiance (Tom, 2026-10-11: started after Curse)

The second game (build order: Curse, Pool, Silver Blades, Darkness). Facts
from the player's own files: the Project's `claude/poolrad_facts.md`
(program, DAX files, saves, the character record, scripts) and
`claude/poolrad_screen_facts.md` (how its program draws its screens).
The Steam / SNEG game files are the same bytes as GOG's (POOL.CFG aside),
so one profile covers both.

How it fits the engine: one more `profile::Profile` (START.EXE 65,231 /
68,592 bytes), and `profile.variant` for what Pool's older program does
otherwise (all zero = Curse):
- **Frames**: no frame tables - boxes drawn by code: block 202's tile 20
  at every corner and junction, 21 down the sides, 22 along the tops and
  bottoms (`layout`'s box mode; the same screens' rows and columns).
- **Credits**: 29-byte print calls (no background push; `printcalls`).
- **Title**: picture 1 (5 s), picture 2 (5 s) with lightning on colour 1
  now and then (`engine/lightning`, the viewer flashes the palette), the
  credits (10 s). No version line, no demo.
- **3D view**: no SKY.DAX - four flat bands (sky / ceiling colour through
  the DS 0x0C26 table, a white line, a light grey band, a brown floor;
  `view3d::Bands`).
- **Scripts**: Curse's opcodes 0x00-0x3D (ECL CLOCK 1 operand), loaded at
  0x9900 with Pool's own memory map; `ecl::vm_address` moves every address
  to Curse's map as instructions are decoded, so the script machine and
  the front end keep one map.
- `variant.unfinished`: while Pool is being built the game page has no
  Play key; Dev Tools has the tests **and the Play Test** (as far as it
  goes).

Steps (each pushed when it works; Curse stays as it is):
1. v0.75.0: the profile, frames, title (with the lightning), credits, the
   Screen Test and the Walk Test (21 of Pool's maps found from the
   scripts; the flat bands), script decoding with Pool's map.
2. v0.76.0: the party menu (11 entries), saved games (13,137 bytes: no
   wall-set block; after a load the walls come from the script's own LOAD
   FILES / LOAD PIECES), POOL.CFG's last folder line (GOG: the game's own
   folder), the 285-byte character record (`party::from_pool` / `to_pool`:
   moved into Curse's layout and back, every field Pool has - a load and
   save gives back the same bytes but the record's in-memory pointers),
   NAME.CHA / .ITM / .SPC, Add Character straight to the list (no "Add
   from where?"), Remove without an Overwrite question, View Character,
   items; BEGIN goes into the saved game's area. Words Pool keeps in its
   program (not GAME.OVR) are marked `text::kInProgram` in the profile
   (`text::Words` reads both).
3. Scripts in play (v0.76.0, most of it): a new game starts in ECL3
   block 0; Pool's ECL CLOCK (one operand: the clock's slot 1, as its
   program's handler); CALL 0x2C90 (the view redrawn) and 0xBA03 (a
   sound), other CALL addresses nothing (as Pool's handler; Curse's log
   them); the view colours scripts set (0xC059 floor, 0xC05F line / band:
   `view3d::pool_bands`, back to the defaults as each area starts); the
   character fields Pool's program gives scripts (Int, race, class, the
   magic-user's level, sex and 0xE4 are plain script memory there, as in
   the original - so its race checks in Podol Plaza and the Temple of Bane
   never match; v0.85.1 (Tom): race is given to Pool's scripts after all,
   so those checks work - SPEC 12); monsters' 285-byte
   records. The sweep (`sweep.cpp events`, GAME=1) walks every square of
   all 30 area scripts with no problems. Fights: step 5.
4. v0.77.0: Create New Character as Pool makes one (create_facts.md):
   its races / classes (no half-orcs; humans C, F, MU, T), the best of six
   3d6 (no +1), HP (one roll, at level 1 at least 2/3 of the die), gold
   only (the classes' money dice x 10, shared), no starting experience and
   no silent training, a cleric's every 1st-level spell, a magic-user's
   Detect Magic / Read Magic / Shield / Sleep, dwarves' and halflings'
   poison effect; "Keep this character? Yes No" (No rolls again), the name,
   the **portrait picker** ("Head Body Keep": heads 1-14, bodies 1-12 from
   HEAD3 / BODY3 by the program's tables), the icon editor, saved as
   NAME.CHA (no question) and listed in CHARLIST.TXT. Pool's rule tables
   have their own shapes (`classes::Layout pool`: THAC0 11 levels, saves
   class x 45, 56-byte class records whose spell slots are the TOTALS
   for levels 2-9, race classes 12 bytes, the spell table's magic-user
   class 1, no hit dice limit, flags / masks at DS 0x5D6 / 0x5DE); the
   GOG sample party's THAC0, saves, slots, thief skills and class flags
   come out exactly as the game stored them. Training: Pool's level caps
   (cleric 6, fighter 8, magic-user 6, thief 9 by its experience table),
   no magic-user race limits. Rest: Pool's keys (Rest daYs Hours Mins
   Inc Dec Exit). Not copied (quirks read from the code, SPEC 12 if ever
   wanted): the new thief's Dex-0 skills in the .CHA until joining, a
   magic-user with no spell left to choose at training getting 1 HP.
   View Character's portrait (v0.84.0): HEAD3 / BODY3 in Pool's box top
   right (cols 28-38, rows 1-11) when viewed from the party menu, as the
   original (its View: DS 0x49F5 portraits on and 0x5376 = 3); with the
   Icon Portrait comfort wherever View is (section 11).
   v0.85.0: **Alter -> Pics** is Pool's "Monsters on/off  Portraits on/off
   Exit" (its ovr16 +1D02; the area word 0x4BFF as Curse's Pics /
   Animation, saved with the game: bit 1 the monsters' event pictures while
   exploring the 3D areas - off: the view stays -, bit 0 the portrait on
   View Character). **Modify** as Pool's program: experience 0 only; a
   stat taken below the race's or the class's minimum goes to the race's
   minimum; no multi-class cleric Wisdom 13; Keep marks the record
   "modified" (its 0x85).
5. Combat (v0.78.0, started; the Project's claude/poolrad_combat_facts.md):
   Curse's fight code with Pool's tables (the ground table at DS 0x2744 -
   Pool's own outdoor pictures and costs -, placement, turn undead at
   0x0447), its effect numbers (the same number often means something
   else in Pool: those Curse rules are off for it), its spells (Magic
   Missile: (level + 1) / 2 missiles of 1d4 + 1, always hitting - the AD&D
   rule, Tom 2026-10-11 (v0.84.0; v0.78.0 had level / 2 as its code was
   read); Lightning Bolt 8 squares; Heal and the later spells not in Pool),
   camp spells, the temple's cures (Curse's prices, no Heal), gem and
   jewel words, no end-of-fight effect list (its program has none - effects
   run out by their own time). Fights in the three wilderness areas (25-27)
   are outdoors on a field made Pool's way: the place under the party on
   the program's 44-wide overland map (DS 0x3648) gives the field's flags
   (its code's compare chain, `combat::pool_terrain`), and its own
   generator lays the stream (always with a crossing), the trees (with
   their tops) and the scatter (`combat::build_outdoors_pool`); every other
   area fights on its 3D map. Fixed for Curse while comparing (its own
   program's lists): Cure Disease takes effect 0x32 (not 0x20), the fight's
   end takes 0x89 and 0x8B away (not 0x4D), hammers spin in flight (not
   glaives). v0.79.0: **Pool's own monster specials** (traced in its
   program: poolrad_combat_facts.md 4 and 4.1): level drain (wight 1,
   spectre and vampire 2 - "is drained a level / N levels": its share of
   the hit points, the highest class level off (its experience the most on
   a tie), the experience the new level needs, THAC0 / saves / slots /
   attacks again; drained at 1st level or animated: "is dead forever"); the
   mummy's touch ("is Diseased" - the rot: each 30 days "Rots...", Charisma
   - 2, after d6 months "Dies rots away"; Cure Disease ends it), its fear
   (once a fight, paralysed d4 rounds; humans +2, a side of 6+ +1) and a
   flask of oil (3d8; fire and magic a point more a die); the ghoul's
   paralysis (63 rounds, not elves), the drider's (d9 + 10, -2); the
   stirge (attached: "Sucks some Blood" 1d4 at its turns until full), the
   mantis ("is held fast", a 3d4 bite at its turns; Strength 19+ breaks
   free), the tiger ("Rakes..." twice 2d4 when both claws hit), the wight
   (only magic or silver hurts it) and the wraith (+0 silver half, other
   +0 nothing), the vampire's charming gaze and its escape at 0 hit points
   ("Turns gaseous and escapes": fled, no experience), Tyranthraxus's
   lightning breath (3 a fight, its maximum hit points along 10 squares,
   after the first round half its turns) and dragon fear (every round:
   Hit Dice 0-3 paralysed for the fight, 4-5 cursed), poison at +4 / +2,
   holders get no free attacks, magic resistance Pool's way (the caster's
   level counts against it). Guesses (noted in the facts): the mummy fear's
   "side of 6" is those standing; the lightning breath aims as the
   computer's Lightning Bolt. v0.80.0: **the races' fight bonuses by
   name** (Pool's code, not Curse's class bits): dwarves +1 to hit a man-
   sized humanoid named ORC, ORC LEADER, GOBLIN, GOBLIN LEADER, HOBGOBLIN,
   HOBGOBLIN CHIEF, GAGOOL or MACE, gnomes one named KOBOLD, KOBOLD
   LEADER, GOBLIN or GOBLIN LEADER; dwarves and gnomes are hit at -4 by a
   size-2 humanoid when the one they fight is named OGRE, OGRE LEADER,
   TROLL, FIRE GIANT or HILL GIANT, gnomes by any BUGBEAR or GNOLL (the
   names read from the player's program). v0.81.0: **random treasure**
   (TREASURE 0x80 + n) as Pool's own code makes it: Curse's weapons,
   armour and scrolls (3 spell bands of its own), a 20 on the plus's d20
   makes +3 (bracers AC 2); 93-98 a d16 of its kinds (potions, rings,
   necklaces, wands ...), 99-100 type 0x45; each kind's ready-made item
   from its program's 19 rows (some by a die); its quirks kept - a weapon
   roll of 48 / 49 repeats the item before, and the javelin of lightning
   reads its words across two rows (a nameless "of Elvenkind" javelin).
   v0.82.0: **the ending** (PROGRAM 8, its ovr19): the dragon's words in
   the text box (three pages: 3, 6 and 4 lines, read from GAME.OVR),
   FINAL<area>.DAX's pictures in the left box (the dragon, then the
   party's figures by its size) and its animations, each frame (speed + 3)
   x its delay in hundredths of a second, played 5 x (10 - speed) / 2
   times round (the last once), no key; then a pause, the screen back and
   **the script goes on** (Pool's PROGRAM 8 doesn't end it, and its
   PROGRAM 3 does nothing - its handler knows 0, 8 and 9 only).
6. Tests (v0.85.0): the sweep's events (every block, every square),
   monsters (every MON file fought), saveload (Pool's area 3 entry sets
   0x4C05 / 0x7F79 / 0x7F7D itself: the test uses another word) and
   monkey runs in areas 1, 2, 4, 6, 8, 25 with fight checks (each party
   fighter can walk to an enemy; the fighter whose menu it is is in view;
   the card's 4 file slots emulated in the playsim). **Pool plays** from
   v0.85.0: its game page has Play (`variant.unfinished` off). Tom's first
   fight (v0.84.0, a 3.2") showed two party members and moves that seemed
   to do nothing - not reproduced (all six placed, Move / Aim work); the
   fixes it led to: the view comes back to the fighter whose menu it is
   (after Aim / View looked elsewhere it stayed there, the fighter off the
   screen), and the party menu's words no longer open five files at once
   (two word sources alive together: on the board the fifth failed).
   v0.85.2: **behaviour checks** (sweep.cpp's `behave pool`, built with
   -DBEHAVE_POOL -DBEHAVE_SPELLS, GAME=1; expectations from Pool's own
   tables - a scratch oracle - and the facts docs' formulas): class values,
   Constitution, creation (every race / class / alignment / sex, dice high
   and low), training, Modify, money, spells in fights, the races' foes,
   backstabs, paralysing hits, turning, level drain - 400 checks. What
   they found and fixed (all Pool only): **every ready class trains** at
   once (Curse's one-class pick isn't Pool's); Constitution's hit points
   +1 over 16 / +1 more over 17 for a single-class fighter only (Curse's
   17-25 scale); Modify's most hit points every die high plus the
   adjustment once; Modify's Strength 17 -> 18 first, then a fighter's
   18/01 (not straight to 18/01) and Keep leaves the rolled hit points as
   they are; a fighter's attacks set by its level (back to 2 when drained
   to 6th); training's 1000 gp counts half a gold piece up; Mirror Image's
   data is the images alone (Curse: images << 4 + level) and an image
   takes a spell as that count says; Dispel Magic works on every target
   in its area once (Curse: the first one, as many passes as targets);
   Friends' Charisma at most 25; a backstab is x (thief level / 4 + 2)
   and only in leather or no body armour. **Phlan's walls** (Tom, a 4.0"
   new game: the 3D view empty after the tour): Pool's LOAD PIECES 0x7F
   loads block 0 into set 1 (WALLDEF3 block 0, three parts - area 3's
   scripts all use it); the engine took 0x7F as "no walls" (Curse's).
   v0.104.2 (Tom: "made up of tiny icons ... artifacts sticking out"):
   that block's tiles are 8X8D3 101-103 - Pool's loader takes a
   multi-part block 0 as 10 for the tile blocks (block x 10 + part); the
   engine read blocks 1-3 (other areas' tiles) - checked against the
   original in DOSBox (the gateway, the Temple of Tyr).
   v0.85.3 (Tom, 3.2"): **the Map stays up while walking in Pool** - its
   step scripts clear the text with an empty PRINTCLEAR and finish a tick
   later, which closed the map at once; now the map waits for them
   (`play::walk_pending`) and closes only for something to read or answer.
7. v0.83.0: **the wilderness** (areas 25-27 while their area word 0x4BE6 is
   0; the Project's claude/poolrad_overland_facts.md, `engine/overland.*`):
   the program's 44 x 36 map of icon numbers (the three areas windows on
   it, side by side), 5 x 5 of SQRPACI.DAX's 24 x 24 icons filling the left
   box around the party, the rider (ICON.DAX, a gallop picture each
   redraw, mirrored facing south or west) on its square; special squares
   showing other icons as the area words say (camps gone, the pyramid and
   the town changed); the land healed after the pyramid (the river and
   dead land's colours, the river passable). The arrow keys face north /
   east / south / west and step: the scripts' step entry first (the map's
   edges and the crossings to the next area are theirs), then the square
   unless it's sea, coast or the lake ("The river's stench drives you
   back." until the land is healed), **12 hours a step**, then the
   arrival entry (places, random encounters) even when the step was
   blocked. Menu "Cast View Encamp Search Look" (no Area); the status line
   gives the map's column; pictures put the 3D view's frame over the map;
   fights outdoors as step 5. Mountains don't stop the party (checked in
   DOSBox, 2026-10-12: the original walks into them, 12 hours a step).
8. v0.89.0: **items and the stats they change** (poolrad_combat_facts.md
   2.2 / 3.2): what a readied item's code (byte 0x3E 0x80 + n) does is
   the game's own table (`items::passive`: Curse's codes 0-13, Pool's
   0x80-0x82 / 0x85 / 0x86 / 0x88 / 0x8A / 0x8B the effect in 0x3D with
   data 12, 0x83 Ogre Power - Strength 18/00 through effect 0x26, "is
   stronger" -, 0x84 keyed to an alignment, 0x87 the boulder - "Must have
   Giant Strength" below 19 -, 0x89 the Spiritual Hammer); before, Pool's
   Ring of Fire Resistance doubled spell slots, its Cloak of Elvenkind
   counted as a Girdle of the Dwarves and the Cloak of Displacement did
   nothing. **Item spells**: Pool keeps those over 0x38 0x17 higher (the
   Potion of Healing's 0x55 is spell 0x3E) and takes it off as it uses
   them (ovr20+1B28) - Pool's potions, wands, the javelin and the necklace
   cast their spells (before: nothing). Enlarge / Strength / the giant
   strength potion give their Strength through effects 0x0C / 0x26 (the
   most of them counts; Enlarge and Strength put the effect on either
   way, "is stronger" when it's more; Strength: d4 a magic-user, d6 a
   cleric or thief, d8 a fighter, over 18 a fighter's 18/xx + 10 a point);
   the potion lasts (d4 x 10) + 40 minutes; Keoghtum's Ointment (0x3A)
   takes the poison and Slow Poison away from the poisoned (nothing said)
   and heals d4 + 8 otherwise; the **Manual of Bodily Health** (0x43): "is
   Reading" for a day, "starts to train" for 30 days, "is hardier" -
   Constitution + 1 (20: an hour's healing, else the original's hit
   points); the Spiritual Hammer's item (code 0x89, "Spiritual Hammer"
   +1). Pool's files keep Strength and Charisma as the original's (SPEC 12).
   v0.89.1 (every item of both games checked, sweep's `behave items` and
   `behave itemtest`): Pool's **Two-Handed Sword +1 +3 vs Undead** (its
   effect 0x03: +2 to hit and damage against monster type 4) and the
   **Cloak of Elvenkind** (effect 0x48, the same handler in both games:
   95 in 100 invisible at a fight's start and after each round, as the
   ring) now work; before, the sword was a plain +1 and the cloak did
   nothing. An item with no charges never runs out (as the originals).
   v0.90.0 (Tom): Pool's "Long Sword +2 Flame Tongue" is, in the original,
   a +2 long sword whose Use casts Find Traps (its record has 0x3D 0x16
   and no effect code, where Curse's same sword has the effect 0x06 with
   0x80) - no fire, so a troll it fells gets up again. The **Game Fixes**
   comfort (section 11, on unless switched off) makes it the AD&D sword,
   as Curse's: Long Sword +1 Flame Tongue. Also fixed in both games: the
   Flame Tongue's blows are fire and magic (kind 9, its handler's), so a
   troll it fells stays down and Pool's mummy takes a point more a die -
   the engine had left the kind out.

## 6c. Secret of the Silver Blades (Tom, 2026-10-12: started)

Facts in the Project's claude/secret_facts.md (from the player's files,
the program and the original in DOSBox; nothing from the game in the
repo). Built a chunk a commit, Play off the game page until it played
(`variant.unfinished`). **v0.117.0: playable** (Tom, 2026-10-18: "go
ahead and mark it playable" - Play on its game page), followed by the
full behaviour checks (every spell, monster, class, item, situation).

- **v0.92.0 - scripts, screens, maps.** The script interpreter (GAME.OVR
  overlay 4) reads the same operand counts as Curse's but 0x3C (none) and
  the new 0x41 (2): following every block from its entry points, every
  instruction of all 22 blocks decodes. The frame is drawn by code, not
  tables: bars of block 202's tiles 52-59 (`variant.bars`; `layout`'s
  bars mode), so `layout::Tiles` keeps tiles 0-19 and a window of 20
  (`variant.tile_window` 40) in its 40 slots - no more memory. The font is
  8X8D5.DAX's block 201 (`Profile::font_file`). The title (5 TITLE.DAX
  steps), the credits (32-byte print calls in GAME.OVR at 0x379) and the
  version line as the original shows them; the sky colours at DS 0x0AA8.
  Screen Test and Walk Test work (16 maps).
- **v0.93.0 - characters and saves.** Secret's 439-byte record is moved
  into Curse's layout field by field (`party::from_secret` / `to_secret`,
  `Format::Secret`; checked byte for byte on the GOG party - only the
  in-memory pointers differ); what Curse's layout has no place for (spells
  101-117 of the book, the 6th / 7th level slots, flags 2, magic
  resistance ...) is kept in `Character::ext` (34 bytes) and written back.
  Its saves are Curse's without the script's bytes (5,469;
  `savegame::read / write` with `script` false); characters' items in
  .STF (67-byte records: Curse's 63 + 4 zero), effects .SFX, characters
  saved alone .WHO (`variant.secret_files`). v0.93.1: its races are
  numbered otherwise (0 tribble, elf, half-elf, dwarf, gnome, halfling,
  human, 7 monster) - the record gets Curse's number
  (`party::race_from_secret` / `race_to_secret`), Secret's own kept in
  ext so a tribble comes back as one.
- **v0.94.0 - the party menu, Load, Begin.** Its 13-entry party menu and
  words (Initialize Mouse/Joystick left out - section 12), the party list,
  Load Saved Game, View's name tables (its races put in Curse's order),
  Begin: a save with no script running starts ECL1 block 16 - Priam's
  house at 3,3 facing south, as the original. Its script blocks are
  numbered across ECL1-3 (NEW ECL 33 after 0x7F12 = 2 is ECL1's 33;
  `OpSet::area_by_block` - v0.95.0 has the whole picture). The Play Test opens (Dev Tools); what isn't
  known yet says so ("Spells and rules aren't in the engine for this game
  yet", "Fights aren't ...").
- **v0.95.0 - the rule tables.** Secret's class / spell tables read from
  its program in their own shapes (`classes::Layout::secret`: 7 classes,
  levels to 18, 119 spells whose rows start with a byte of their own,
  7 spell levels, race tables in its race order); `classes::Tables` holds
  as many bytes as the game's tables are (on the heap). Checked: the GOG
  party's THAC0, saves, thief skills, spell slots and books come out of
  the tables as their files have them (but a dwarf's saves - his
  Constitution effect, still to work out). Spell slots of the 6th / 7th
  levels go to `Character::ext`; spells 101-117 to its book there.
  Its areas, corrected: 0x7F12 IS the area (1-6; its interpreter's
  set-area, as Curse's) and the areas share the numbered files two by two
  (file (area + 1) / 2); block numbers are unique across a family's files,
  so a block its area's file hasn't is found in the others
  (`play::open_area_dax`); monsters and icons are MON1* / CPIC1 for every
  area (`area_fmt`); LOAD PIECES 127 = no set.
- **v0.96.0 - the scripts' view of a character.** Secret's interpreter
  has its own field switch (`party::script_value_secret` /
  `script_set_secret`, `OpSet::secret_fields`): Curse's codes on Secret's
  fields, the race in its own numbers, new ones (Charisma, HP max and now,
  gems, each class's level), the status in its numbers (0x100), the 75
  memorized spells; no 0xE4.
- **v0.97.0 - View Character** in Secret's own layout (bars at rows 0,
  8, 16, 20, 23 and a divider at column 19; name / status, sex and age,
  Hit Points, alignment, race, class, Experience:, level, the stats,
  Armor Class / THAC0 / Damage, Encumbrance / Movement; its own words) -
  pixel for pixel the original's on the GOG party (DOSBox). Its menu: Items
  (with items) and Exit; the paladin's Heal / Cure and the right middle
  panel (empty for a party without items - what fills it to be seen) not
  yet.
- **v0.98.0 - item names.** Its 124 name words (21 bytes each) and ITEMS
  type file are read; its item types are its words' numbers (arrows 30,
  quarrels 12, darts 5; the elves' bows and swords 22-25, 18, 19). An
  item's name is the one its record keeps (`items::Names::stored_names`:
  "Two-Handed Sword of Giant Slaying" isn't made of its words). Not yet:
  how it renames an item it identifies or splits. (v0.115.1: wrong - its
  names are made from the words, as Curse's.)
- **v0.99.0 - fights.** Its battlefield tables are Curse's at its own
  places (DS 0x1A9E ground, 0x350-0x384 the placing tables; no terrain
  table); its monsters' 439-byte records are moved into Curse's layout
  as the party's (an NPC who joins keeps his extension); a monster's
  items have no name of their own in MON1ITM (left-over bytes), so the
  name is made from its words. The effects are its own numbers (GBC's
  lists and its own View names, its MON1SPC): what Curse's numbers mean
  there is often something else - those are Secret's number for the same
  thing (deadly poison 0x40 / -2 0x56, paralysis on a hit 0x58, immune to
  nonmagical weapons 0x67, to fire 0x5D, cold 0x62, electricity 0x06,
  the iron golem's spell immunity 0x4F as Curse's immunity to spells,
  the gazes 0x3A / 0x3B, breath 0x5A / 0x53 / 0x50, frightened 0x6F,
  berserk 0x6B, its fire shield 0x70) or nothing; 0x51 and 0x60 (unnamed
  in Secret, used by its monsters) taken as Curse's (half damage, the
  hug). The effects a fight's end takes away: its DS 0x0A9A list. Words:
  Curse's where Secret's GAME.OVR has the same text (most of the menu,
  hits, results, treasure); the spells' results are worded otherwise
  there ("unaffected", "flees in terror") and say nothing yet. Turn
  Undead: its table isn't found yet - no Turn on the fight menu
  (`Tables::turn_known`; section 12). Its new monster abilities
  (petrifying touch 0x41, the pyrohydra's breath 0x43, the confusion
  gaze 0x46, +4d6 fire 0x68, +3 weapons to hit 0x3C, half damage from
  piercing / cutting 0x42, immune to fear 0x5C) not yet. CALL 2DCB, after
  the scripts move the party (0xC04B-D), is its 3D view redrawn (Curse's
  CALL 2E10).
- **v0.100.0 - the start, the walls, treasure and camp.** A new game
  begins with ECL2's block 17 (the shared one), as the original: the four
  opening texts over BIGPIC 119, then 0x7F12 = 1 and NEW ECL 16 (Priam's
  house). Secret's big pictures are PICTURE 112 and up
  (`variant.bigpic_from`; Curse 120). LOAD PIECES 127 loads nothing and
  leaves the set as it is (v0.95.0 cleared it: block 21's three parts in
  sets 1-3 lost set 3, and Priam's house had no walls). The treasure
  screen shows its picture (PIC 60, `variant.treasure_pic`) and "Each
  character receives ... / The party has found treasure!" in its order
  (the program's two words). The camp shows its picture (PIC 59,
  `variant.camp_pic`), "The party makes camp..." and " CAMPING" after the
  time on the position line (both games' programs print it: Curse's camp
  says it now too). All checked against the original in DOSBox.
- **v0.101.0 - camp magic.** Its menu, the level names ("1st".."7th" +
  " Level", `magic.level_word`), 119 spell names (35 bytes each), its
  words; Memorize / Cast / Scribe / Display / Rest as Curse's, with 7
  spell levels: slots 6 and 7 and spells 101-117 kept in the record's
  extension (`classes::slots`, `in_book`, `to_book`; magic.cpp works to
  the tables' `slot_levels()`); no "NAME can memorize:" line (the kinds'
  counts from row 18); the confirmation "Memorize" / "Scribe" + " these
  spells?" (`magic.these_spells`); Display names an effect by Secret's
  own table, an entry an effect number (`magic.effect_names`; no name:
  left out, as the original). Checked against DOSBox (Dominic's
  grimoire, the counts, Display). The items' list words (Next / Prev /
  Exit, "'s" ...) mapped too. Not yet: the spells' result words in camp
  ("is Blessed" - Secret's are worded otherwise), Heal (6th level) and
  the new spells' camp effects.
- **v0.105.0 - the spells' words.** Secret's spell routines (its
  handler table: DS 0x8A8E + 4 x spell, set at run time;
  secret_facts_2.md 14) say "is " + a word: mostly the effect's own name from its effects
  list ("is Blessed", "is Held", "is Hastened", "falls Asleep"), else
  "Healed" / "Affected" / "Unaffected" / "Protected" or a word in the
  routine's code ("is invisible", "is un-cursed"). The profile's joined
  words (`Profile::joined`, `text::kJoined`) put the two together; both
  its fight and camp tables say them. Its renumbered spells: 36 is Heal
  (Curse: Animate Dead) - disease, blindness, feeblemind cured, then the
  most hit points less 1d4 (`FullHeal`); 56 Harm (Curse: Restoration) -
  diseased, hit points down to 1d4 (`HarmTouch`); 63 the Elixir of Youth
  (Curse: the party invisible) - 1d4 + 1 years younger, at least 18
  (`Youth`); 96 the druids' Charm Person or Mammal (as Charm Person: the
  engine doesn't tell mammals apart); 98 the druids' Cure Light Wounds;
  90 Barkskin runs Heal's routine in the original (no effect: its
  handlers give everything) - kept so; with Game Fixes (v0.196.17) AD&D's:
  no healing, effect 0x0D for 4 + the level rounds (section 12). Its item words (Use ... Id, Select) mapped by
  their text; its cures' effect numbers (blindness 0x21, diseases, 0x44
  feeblemind ...). Cure Blindness says "can see" alone, as its routine.
- **v0.106.0 - its monsters.** Its effect handlers (DS 0x87EA + 4 x
  (effect - 1); secret_facts_2.md 15) give its new abilities
  (`MonFx` Secret fields): the iron golem only hurt by +3 weapons, the
  cockatrice's stoning touch, the remorhaz swallowing on a natural 20, the
  pyrohydra's fire (8, every turn), the umber hulk's confusing gaze, the
  white dragons' cold breath (3 lines of 7) - its red dragons' fire is
  0x68, not 0x53 -, the giant slug's spit by its rule (0x51 - not Curse's
  half damage), the dreadlord's immunities (fear; charm and sleep; poison
  and paralysis). New words "breathes cold" / "breathes Fire" (joined),
  "is swallowed whole", "stares blankly". The original has no Turn Undead
  (its fight menu: Move View Aim Use Cast Quick Done) and no "The party
  has lost" - the engine already matched.
- **v0.116.4 - Secret's temple Raise Dead** (DOSBox: Guy, Con 18, 95
  maximum HP, raised: Con 17, 1 / 95): a point of Constitution, its own
  and the one in use, the maximum hit points kept (the engine rebuilt
  them for the lower Constitution: 87).
- **v0.116.3 - the remorhaz's swallow** (GAME.OVR 0x128F1): after "NAME
  is swallowed whole" come "NAME is killed" and, half the time, "REMORHAZ
  belches in satisfaction", else "NAME is digested instantly" (no second
  "is killed").
- **v0.116.2 - Secret's fight colours** (DOSBox, the assassins' room at
  15,12 of New Verdigris): its fight pictures already have dark grey where
  Curse's have black (DUNGCOM's 30 frames: the plain floor all colour 8),
  so its fights and icon editor don't swap colours 0 and 8 as Curse's
  palette does, and the field's empty squares are dark grey
  (`variant.fight_unswapped`) - the floor was black, the editor's
  background grey. The fight screen then matches the original's.
- **v0.116.1 - Secret's version screen**: as the original's (START.EXE
  0x1E9) - "Secret of the Silver Blades" (row 22) over "Version 1.30 ...
  May 18,1990" (row 23), black on a green bar, and "Play Demo" under them
  after its own prompt (the menu was pushed off the line by the version).
- **v0.116.0 - Delayed Blast Fireball's delay** (secret_facts_2.md 26):
  "Blast Delay in segments (1-50)? " after the square is picked; (n + 5)
  / 10 rounds - none: at once as before; else "NAME Sets a delayed blast
  fireball." and at the end of that round "Delayed Blast Fireball goes
  off" at the square: those in its area then take the caster's level d6
  + level (fire, a save for half), the fireball's picture there.
- **v0.115.2 - Secret's View coin choice** (Trade / Drop / Deposit): on
  the character's own screen, the coins picked on its money panel (copper
  first, the line lit from column 20 to 37) as the original; the panel's
  numbers end at column 37 (its code: column 38 - the length; they were a
  column right).
- **v0.115.1 - Secret's item names are made from their words** when
  shown, as every game's (DOSBox, secret_facts_2.md 25): its records' own
  names are left-overs of a list line (the original writes " No   Mace +1 "
  there), so "Two-Handed Sword of Giant Slaying" shows as "Two-Handed
  Sword of vs Giants" and "6 Arrow +1" as "6 Arrows +1"; identified,
  halved and joined items are named by Curse's rules (the hidden words,
  0x35, as Curse's).
- **v0.115.0 - Secret's vault** (secret_facts_2.md 24): the bank's
  Deposit / Withdraw (its script sets the area word 0x4CFC, then COMBAT)
  open the vault - the treasure's screen under the script's picture,
  "View Take Pool Exit" (Take only with something there): Take its coins
  and items, Pool the party's coins into it, View with **Deposit** in
  Drop's place (coins: "How much X will you deposit? "; items: at once,
  put away first; the items menu "Ready Trade Deposit Halve Join Exit"),
  leaving writes `VAULT.DAT` in the save folder as the original's (7 coin
  counts of 4 bytes, then 67-byte items in the list's order) - one vault
  for all saved games, as the original's. Checked in DOSBox with a save
  made by the engine at the vault's door.
- **v0.114.0 - Secret's Alter** (secret_facts_2.md 23): "Order Drop Speed
  Icon Level Exit" with no prompt, its own words (and the icon editor's
  menus - they were empty for Secret); **Level** - "Novice Squire Veteran
  Adept Champion" (area word 0x4CF4, Veteran at the start): the other
  side's monsters come into a fight with hit points x (level + 2) / 4.
- **v0.113.0 - Secret's exploring menu**: "Move Area Cast View Encamp
  Search Look" (GAME.OVR 0x198E3); Move switches the menu line to "Exit"
  as the original's move mode, a script or Exit ends it (SPEC 12: the
  movement keys move either way).
- **v0.112.0 - Secret's sound** (secret_facts_2.md 22): its START.EXE
  keeps Curse's sound driver (segment 0x7E4) with 13 sounds - Curse's
  byte code but the magic missile's - so Tandy and the PC speaker play as
  in Curse; its Tandy byte code lies past the driver's own code, so the
  engine reads two parts of the segment (`sound::Layout` lo2 / hi2; ~4 KB
  in all). SOUND.DAX (a second driver - AdLib, Innovation, Covox, Tandy,
  speaker - and a "GLBR" parts file) isn't used.
- **v0.111.0 - Secret's Create New Character and Modify** (secret_facts_2.md
  21; checked against a magic-user made in DOSBox - the same record but
  the rolls): its words ("Pick Race" ...), its race order (Elf, Half-Elf,
  Dwarf, Gnome, Halfling, Human), each roll with its races' adjustments
  (dwarves Con +1 Cha -1, elves Dex +1 Con -1, halflings Str -1 Dex +1),
  200,000 experience (two classes 100,000; three, and magic-user /
  thief, 66,667) trained silently to its level (a magic-user to 9th), no
  money, its races' effects (gnomes without the giants' one), a new
  magic-user's Detect Magic / Read Magic / Shield / Sleep and the lists
  its silent training teaches at magic-user levels 6-9, the default icon
  colours. Modify: its "Add Subtract Keep Exit" (Add / Subtract = the
  arrows), the stats at rows 9-14 and the hit points at row 3 as its View,
  a character with its own starting experience. Human Change's new
  magic-user spells as Curse's.
- **v0.110.0 - Secret's Add Character: "Add from where? Secret Curse
  Exit"** (secret_facts_2.md 20): Secret its own characters (.WHO and the
  saved games' members); Curse - the .GUY files in Secret's save folder (as
  the original) and, with Add Characters (more characters), Curse's own
  save folder on the card (its .GUY files and saved games' members). A
  Curse character comes as Secret takes one in: its record, but no items,
  money or effects, no spells in memory, the spell book without the spells
  Secret numbers otherwise (36 56 63 90 96 98 100); a paladin gets one
  cure of disease and Protection from Evil, a ranger the giant-class bonus
  (also made with Secret's new paladins / rangers now). The earlier
  game's folder is the selected game's: Curse - Pool, Secret - Curse.
- **v0.109.0 - Secret's spells past 100** (secret_facts_2.md 19): Death
  Spell (2 x 4d20 points spent by Hit Dice - 0 1, 1 2, 2-3 8, 4-5 16, 6 16
  or 20 over 51 HP, 7-8 20, more never; no save) "drops dead";
  Disintegrate (magic resistance, a save or dead) "disintegrates"; Globe
  of Invulnerability "is Protected"; Stone to Flesh (fights and camp: the
  stoned back up with 1 HP, "is no longer a statue" / "is not stoned.");
  Flesh to Stone (a save or stoned) "is turned to stone"; Delayed Blast
  Fireball (level d6 + level, fire and magic, the fireball's area);
  Mass Invisibility (the caster's side, "is Invisible (spell)"; camp too);
  Power Word Stun (no save: 1-30 HP 4d4 rounds, 31-60 2d4, 61-90 1d4 of
  effect 0x6A - its turns lost) "is STUNNED". 101-109 have no workings
  (the original's empty routine). Its monsters keep their record's magic
  resistance (0x1A5: the drider 15, the lizard king 20 - by the caster's
  level as Curse's) and flags 2 (0x15E: 8 = the iron golem, dreadlord,
  otyughs - Slay Living and the Death Spell leave them be).
- **v0.108.1 - Secret's training hall** (secret_facts_2.md 18): free (its
  program has no price and no "Training costs" word); the hit points a
  level from its own tables (DS 0x9B0 the count at level 1, 0x9B7 the
  sides - 7 classes; the better of two rolls, as Curse); its demihuman
  limits also stop clerics (dwarves at 8th level, elves and gnomes at
  7th). The temple's list keeps the shop's bar at row 16, as the original.
- **v0.108.0 - Secret's temple, shops' words, Appraise** (secret_facts_2.md
  17): the temple's menus ("Heal View Pool Appraise Exit", "Heal Exit",
  "NAME, how can we help you?") and the cures' names (START.EXE's data);
  **no prices** - a cure is done at once and says what it did (its own
  overlay, GAME.OVR 0x5AFE): Cure Blindness "can see!" / "is not blind";
  Cure Disease (0x1F 0x22 0x2B 0x2C) "is cured" / "is not Diseased"; the
  wound cures 1d8, 2d8+1, 3d8+3 and Heal (to all but 1d4 - a byte, so near
  full it heals all; and blindness, feeblemind, the diseases: "is cured",
  then "is fully healed") - "is healed", "has no need of healing", the
  dead "must be raised from dead", the stoned "can only be healed by a
  stonemason", the gone "is not here"; Neutralize Poison (0 HP -> 1, okay
  again) "is no longer poisoned" / "is not poisoned"; Raise Dead (not
  elves: "cannot be raised"; a point of Constitution, 1 HP) "is
  ressurected" / "is not dead yet"; Remove Curse "rejoices.  The curse
  has been lifted!" / "is not cursed"; Stone to Flesh "is turned to
  flesh" / "is not petrified". The priest's / shopkeeper's coins words,
  Take's words (its " will you take? " has its own space), Appraise's
  words and values - Curse's halved (gems 5 / 25 / 50 / 250 / 500 /
  2500; jewels' ranges and bases halved: `variant.appraise_div`), a kept
  gem / jewel item type 47, words 122 / 123; the training hall's words
  (its training itself: still to check).
- **v0.107.0 - View Character's menu** (all three games; coab's ovr020
  rules, each game's own words - `profile::view_facts`): Spells (the
  memorized ones, only looked at), Trade (coins to another member: "Trade
  to?", "Select type of coin ", "How much X will you trade? " - too heavy:
  "Overloaded"), Drop (coins; at a treasure or in a shop onto the
  counter), a paladin's Heal (twice the paladin level, once a day: its
  effect - "NAME feels better" / "is unaffected") and Cure (the diseases,
  "is not diseased" + "cure anyway: Yes No"; the week's cures in the
  record's 0x191 - Secret's 0x6D, mapped there -, given back when its
  effect ends: `magic::tick_affects`); Pool has no paladin's powers. In a
  fight View keeps Items and Exit. Secret's View shows its money panel
  (copper first, rows 9-15) and the readied weapon / armour at rows 21-22,
  as the original (secret_facts_2.md 16). Not yet: Secret's Deposit (its
  vault).
- Not yet: the items and
  their words (Secret's item word table differs), Modify ("Add Subtract
  Keep Exit"), Add Character's "Secret Curse" (importing Curse's
  characters), the camp (spell names, 6th / 7th level spells), the
  scripts' view of a
  character (Secret's own offsets and race numbers), the spells' words
  and its new monster abilities in fights, sound (SOUND.DAX), the sky and
  approaching monsters (SPRIT1).

- **v0.120.1 - its monsters checked** (Tom, 2026-10-18: every monster,
  ability, spell, item, situation): sweep's `behave secret` ONLY=allmonsters
  - all 70 MON1CHA records as a fight loads them (and the Level), every
  effect its monsters use against its handler, their own turns, the
  fight's end (2,289 checks). Fixed: the giant slug (0x5A: blunt weapons
  do nothing - not Curse's acid breath), the dragons' breath immunity
  (0x49) and their breath held when a friend is in the way, the iron
  golem (0x4F: magical fire heals it, electricity slows it 3 rounds,
  nothing else hurts), the hell hound (breathes every turn, adjacent, then
  fights), the pyrohydra (none in the first round), the stone gaze's
  range 6 and its reflection (0x48), the umber hulk and slug's reach,
  the phase spider's poison and the dreadlord's paralysis on attack 1
  (10 rounds), the weapon's +1 for type 26 too; two of Secret's own
  mistakes go with Game Fixes (SPEC 12). secret_facts_2.md 29.
- **v0.121.1 - its spells checked**: all 117 against its handlers
  (ONLY=allspells, 432 checks). Fixed: camp spells on the whole party
  (its table's 3, not Curse's 4: Bless, Prayer, Haste, the
  invisibilities, Barkskin), slots by Wisdom 17 / 18 (cleric 6th / 7th)
  and Intelligence 12 / 14, clerics learn Heal, rangers magic-user
  spells; "person" by its race and flags (Charm, Hold, Sleep, Snake
  Charm); Faerie Fire's effect 0x47; Feeblemind's class table, Enlarge's
  Strength 23 from 12th level, the Globe up to 4th level, Mirror Image
  takes blows, Barkskin heals as Heal, the Elixir its user only, Slow
  Poison's revival and time, Entangle nothing; the clouds' ground values
  0x1D / 0x1B; words. Four of Secret's mistakes with Game Fixes (SPEC 12).
- **v0.124.0 - its items and situations checked** (5,412 Secret checks,
  0 failed). Items (every one of its 273 item records): the Gauntlets of
  Ogre Power (18/00 by Secret's code table, `items::kSecretPassive`), the
  stat effects (Giant Strength 21, Strength, Enlarge, Friends,
  Feeblemind), the Ring of Wizardry (doubles 5th level only), armour's
  +3 movement only for armour with a plus, its scrolls, its items'
  effects in fights, its random treasure (TREASURE 0x80 + n), Add
  Character's NPC test. Situations: the races' and ranger's fight effects
  by Secret's own handlers, spell slots and books (spell 36 Heal; 4
  attacks past 12th level, rangers 14th), creation's and training's hit
  points, ages and a thief's 2d6 gold, op 0x41 (EXPERIENCE, 26 uses
  ignored until now) and its words, a day's rest across Rests, Modify's
  hit point limits, Sell's bundle prices and its platinum-first payment.
  The original reads the engine's saves (DOSBox). The ITEMTEST
  characters for Tom (sweep `testchars`, GAME=3). secret_facts_2.md
  29.items / 29.situations. The Game Fixes key shows on Secret's
  Settings (its own help text); the magic tables are read straight into
  their block (no 4.5 KB copy at a fight's peak).

## 6d. Pools of Darkness (Tom, 2026-10-17: started after Secret; playable since v0.141.0)

Facts in the Project's claude/darkness_facts.md (from the player's GOG
files; nothing copied). Its own program generation: GAME.EXE (EXEPACK,
data segment at image 0x9E70) + GAME.OVR (the same overlay stubs as
Secret's), one file a kind (ECL1 with all 56 scripts, GEO1, WALLDEF1,
8X8D1 VGA tile sets, PIC1 ...), 510-byte records, saves .PTY / .SAV /
.THG / .EFX, a vault a save slot (VAULTx.DAT), VGA pictures (256
colours: the S3 / C5 boards; the classic boards in its EGA mode, as
EGA.DRV does). Its scripts are Curse's opcodes with ten operand counts
changed (darkness_facts.md 2): 55 of 56 blocks decode with them.
The plan, a chunk a commit: the profile and the scan (variant.unfinished
on), the title, the record and the party menu / Load, the VGA pictures
and their EGA colours, the 3D view (WALLDEF1 / 8X8D1 / BACK1 / SKYGRND),
the scripts' changed ops, the rule tables, fights, the rest.

- **v0.118.0 - the profile, scripts, title.** GAME.EXE (64,203 / 72,784
  bytes) is recognised: Play off its page (`variant.unfinished`), the
  Dev Tools' tests on. Its scripts' operand counts (`kDarknessEcl`). Its
  pictures are VGA blocks (`variant.vga`): on the 4-bit canvas each pixel
  is drawn in its palette entry's EGA nibble (`pic::draw_vga_block`) -
  exactly what the original's EGA mode shows (DOSBox: TITLE.DAX's three
  pictures match pixel for pixel, the standard 16 colours, no palette
  programming, no dither; values below a picture's first entry are EGA
  colours themselves); on an 8-bit canvas the indexes and the palette
  (the S3 / C5 boards: later). A VGA block's frame count is a u16 (the
  wall sets have 256 tiles). The title: TITLE 1 (Forgotten Realms), 2 (the
  game's), 3 (the credits - a picture: no print calls), then "POOLS OF
  DARKNESS 1.10" / "Play Demo"; its font 8X8D0's block 201. Not yet: the
  frame (BORDERS.DAX's four styles), the Walk Test (says "not yet").
  v0.118.1: the full operand counts (darkness_facts.md 5: 0x22, 0x29 none,
  0x27 four then as many as the 4th says - `ecl::kCount4` -, 0x31 two then
  as many as the 2nd; 0x23 END ends a stream - `OpSet::end_op`; no LOAD
  PIECES): all 56 blocks decode. The surveys (darkness_facts.md 5, 6):
  the scripts' memory is byte addressed - a 1 KB game block, the selected
  character's 510-byte record itself (0x401 + offset), the script - so
  ecl_vm needs a byte-map mode; LOAD FILES takes a map and a "look" (walls
  1-3, tiles, background, combat ground at once); CALL takes 1 / 2 / 3.
  The record and the saves (.PTY = the game block + position + file
  names), the rule tables' places.
- **v0.118.2 - the record and the saves.** `party::from_darkness` /
  `to_darkness` (Format::Darkness; Character::ext grows to 123 bytes for
  what Curse's layout has no place for - shared with Secret's where it
  means the same), `darkness_script_set` (the fields its scripts may
  write), `savegame::read_darkness` / `write_darkness` (SAVGAMx.PTY),
  POOL4.CFG's first folder. The GOG party round-trips byte for byte.
- **v0.119.0 - the frame; the Screen Test.** Its frame is drawn by its bar
  routine (`layout::Tables::chain`): BORDERS.DAX's 11 pieces (0-3
  corners, 4 / 5 bars, 6 / 7 junctions, 9 the row-16 bar's left end) in
  tile slots 20-30, the area map's 20 tiles (8X8D0 block 202) in 0-19
  (`layout::load_vga_tiles`, their EGA colours); the outer frame, the
  row-16 bar, the column-16 divider and the 3D view's box, the fight's
  frame (darkness_facts.md 7.1). The Screen Test's exploring frame
  matches the original's EGA screen in all 225 frame cells (the GOG
  start at the docks). The style the scripts choose (game byte 0x39:
  0 gold, 1 red knots, 2 green, 3 skulls; 4 = gold): with the Play Test.
- **v0.120.0 - the 3D view; the Walk Test.** LOAD FILES' look N is
  WALLDEF1 N (wall sets 1-3), 8X8D1 N (256 tiles, numbered as the walls
  use them - `view3d::World::dk`, `view3d::load_vga_tiles`; the program
  skips 32 bytes after the nibbles when the entries are 0x20 and 0x70 on)
  and the background: BACK1 N indoors, SKYGRND outdoors (1 day; 2 night
  from hour 14, 3 overcast, 4 the red sky for the other frame styles -
  the Play Test), an 88 x 88 picture on the heap (`view3d::load_back`).
  The area map's frames: walls 0-15, arrows 16-19. The Walk Test at the
  docks (GEO 16, look 1, 11,2 S) matches the original's EGA view in all
  7,744 pixels.
- **v0.121.0 - the party menu, Load, Save.** Its files (`variant.
  darkness_files`: .SAV / .PC records, .THG items, .EFX effects,
  SAVGAMx.PTY; POOL4.CFG's first folder), its party menu (13 entries from
  DS 0x11B9, at column 9 all green - `variant.party_menu_col`), Load's
  "Load from where? Pools Secret Exit" first (Pools: its own saved games;
  Secret: not yet), View's name tables (its races renumbered, its three
  coins in Curse's places 4-6). The GOG party loads (HP, levels, saves as
  the original shows them). Begin: with the scripts' memory (next).
- **v0.122.0 - the scripts' memory; Begin into Phlan.** `OpSet::byte_map`:
  the scripts' memory is bytes (a 1 KB game block in GameState::area1, the
  selected character's own record at 0x401 + its offset -
  `party::darkness_byte` / `darkness_script_set` -, the script), an
  operand's code giving the size; the engine's own Curse addresses turned
  into its places (`Vm::dk_addr`: 0x4BF2 -> 0x16, the clock 0x4BC6 ->
  0x05, 0xC04B -> x ...). Its own opcodes (`Vm::dk_step`): PRESS KEY,
  JOURNAL n, LOAD FILES' map and look (`Host::load_look`), YES NO, END,
  TREASURE's coins and ITEM0 rows, WHAT MENU, SOUND (logged), CALL 1 / 2
  / 3, FIND NPC, DELAY 600 ms, SHOP n, EXPERIENCE x 100; the results
  written at their operand's size. The frame's style (game byte 0x3A,
  `Host::style`) and the background (indoors BACK1, outdoors SKYGRND by
  style, hour and overcast). Begin with the GOG party: block 16, Rolf's
  tour of Phlan runs (its pictures, text colours, sounds: next).
- **v0.123.0 - event pictures.** PIC1's animations (78 blocks, all read):
  their own header (palette, EGA nibbles, the key frame, the frame the
  loop goes back to, per frame a packed size and a delay in tenths; 99 =
  it stops there), frames packed with 257 - c runs on top of the DAX's,
  every frame but the key one XORed with it (`pic::DkAnim`,
  `parse_dk_anim`, `draw_dk_anim` - two readers in step, nothing held
  but the header). BIGPIC1 from block 0xF0 (`variant.bigpic_from`), drawn
  as VGA blocks. The text colour is the scripts' byte 0x39 (0 or past 15:
  green). Under an event's picture there is no position line (as the
  original; it comes back with the 3D view). Rolf on the docks matches
  DOSBox's EGA screen pixel for pixel (its mouse pointer aside).
- **v0.125.0 - exploring, camp, View.** The exploring menu starts with
  Move as Secret's ("Move Area Cast View Encamp Search Look", DS 0x2F3A);
  the position line's minutes are tens x 10 + ones as one number (ovr
  0x36ECB: a script's ADD shows before the clock carries). The camp: PIC1
  128 (the campfire) in the view, "the party makes camp..." (DS 0x214F),
  Rest and Fix off the menu when byte 0x2B = 1 and 0x2C >= 100 (its camp,
  ovr 0x104F1 - the town). View Character in Secret's places inside the
  outer frame alone, the experience without commas (darkness_facts.md
  34); its menu from one string (DS 0x2D50: Items Spells Trade Deposit
  Drop Lay Cure Exit - Lay = Heal, effects 0x6D / 0x6E), its questions
  in its data segment; the 141 memorized places counted for Spells. Item
  names from its 125 words (DS 0x3354), ITEMS without a head. Area,
  camp, Binky's and Guy's View match DOSBox (mouse pointer aside).
- **v0.126.0 - the items screen.** Its menu from one string (DS 0x2DA1:
  Ready Use Trade Deposit Drop Halve Join Sell Id; the offers as its ovr
  0x249A0 makes them - Use where byte 0x02 allows, Deposit in the vault,
  Sell / Id in a shop), its words in its data segment (DS 0x1738 on) or
  its item overlay, the outer frame alone. Binky's items match DOSBox.
- **v0.127.0 - the rule tables.** `classes::Layout` dk (with secret: its
  rules otherwise Secret's): levels to 40 - THAC0 rows of 22, saves rows
  of 105 to 21st level, 301-byte class records (experience to 11th level
  then a step a level, ovr 0x39349; slot TOTALS for spell levels 1-9 to
  29th level), 127 spells with class codes 0-3, thief skills to 18th;
  slots 8 / 9 and spells 118-126 in the extension. Its slots (ovr
  0x3809F, 0x3860C, 0x3874F): Wisdom's extra cleric slots, no 6th / 7th
  under Wisdom 17 / 18, paladins past 8th cleric 1-4, rangers past 7th
  druid 1-3 and magic-user 1-2, magic-users without 6th-9th under
  Intelligence 12 / 14 / 16 / 18. Saves: a dual-class human's former
  class counts once the new one has passed it (ovr 0x387B0, 0x38C8A).
  The playsim's RULECHECK: the GOG party's six records - THAC0, saves,
  thief skills, attacks, class flags, slots 1-9, books 1-126 - all as the
  original stored them.
- **v0.128.0 - magic (camp).** Its magic menu, level names (whole, 9),
  spell names (127), effect names (129) and the screens' words (its data
  segment or GAME.OVR; the kinds' "    Cleric :" with the counts after
  them), Rest off the magic menu in town as the camp's; Display lists only
  the effects in its 32-byte set (GAME.OVR 0xEB7D, its Display at ovr
  0xEBB1), the names in the prompt colour; Cast and View list a spell held
  more than once on one line, "(n)"; its lists start on the page's last
  spell (DOSBox). The 141 memorized places are packed from the end into
  Curse's 84 (the rest in ext) and written back from the end
  (`party::from_darkness` / `to_darkness`). Memorize, Cast and Display
  match DOSBox (Dominic, the GOG party). What spells do in camp: not yet
  ("Can't be cast here...").
- **v0.129.0 - the sound effects.** Not Curse's byte-code driver: digitised samples
  played by DigPak drivers (SND.COM, the one STARTUP.EXE chose; POOL4.CFG
  line 1: 1 Sound Blaster - GOG -, 2 AdLib, 3 / 4 Tandy EX-TX / SL-TL, 5
  PC speaker). SOUND v (op 0x2C; 2-12 - 13 / 14 play nothing; 0x80 + n
  music - played since 2026-11-14, 5b) and the program's own calls play ZOUNDS.DAX block v - 1
  - whole, its 8SVX header included - at 9,000 Hz
  (`sound::Clips`, the profile's `clips`; `sound::ClipPlayer`; each block
  read from the card as it sounds, `sound::load_clip` - up to 5 KB while
  it plays, `dax::find_entry` instead of the 3 KB index). Tandy: the
  samples; PC speaker: as IBMSND.COM makes them (`pc_speaker_levels`).
  Curse's sound numbers stay the engine's; the profile's `clips.ids` turn
  them into Darkness's (the magic hit with stars 6, without 9, sling /
  flask 9, no title sound); turning is silent (`clips.quiet_turns`).
  Facts: the Project's claude/darkness_sound_facts.md.
- **v0.130.0 - training.** A hall's script sets byte 0x30 (127: every
  class) and runs PROGRAM 0: the party menu's Train Character and Human
  Change (the engine's 0x7EA8 is that byte). Free, a level at a time, the
  experience past the next level's kept to one under the one after
  (Curse's / Secret's rule, the journal's words); its race limits
  (darkness_facts.md 36: gnome clerics stop at 7, no dwarf / elf cleric
  limit); hit points as Secret's (the better of two rolls, past the last
  hit die 3 / 2 / 1). Its words GAME.OVR 0x1868F on. The playsim: Dominic
  (cleric 14, +1,000,000 experience) trains to 15, +2 hit points.
- **v0.131.0 - Secret's characters.** Load from where? Secret: Secret's
  saved games in its folder on the card (SAVGAMx.DAT's members - seek
  0x1414 -, each .SAV / .STF / .SFX), Add from where? Secret: its *.who
  (439 bytes, not its NPCs). Converted as Darkness's ovr 0x11903 does
  (`secret_to_darkness`): copper, silver, electrum and gold gone, its own
  race number, a human's highest former level 0, icon flags and flags 2 =
  2, bundles left out, type 0x2D / 0x3A's bytes, the class values again;
  Load doesn't take Secret's game state (a new game). Secret's GOG party:
  AC and HP as DOSBox's import but Malachite's HP (58, the original 61 -
  its recalculation's Constitution part: with creation's survey).
- **v0.132.0 - approaching monsters.** SETUP MONSTER's sprite from
  SPRIT1.DAX: an 88 x 88 animation over the whole view, its frame by the
  distance (0 near, 1 middle, 2 far), 0 and 13 swapped and 13 see-through
  (darkness_facts.md 3.5) - not yet compared with DOSBox (none met).
- **v0.133.0 - the overland.** Flag 0x24 = 1 outside a dungeon (0x22 =
  0): the map picture by region (0x3A) from DS 0x7D08 (BIGPIC 240, 241,
  242, 242, 245) over the view and panel, the party CURSOR.DAX block 1
  (8 x 8, 13 see-through) at ((x + 1) * 8, (y + 1) * 8), x / y in 0x25 /
  0x26 held to 0-37 / 0-14, eight directions (a turn 45 degrees), twelve
  hours a step; the menu Move / Encamp (Move: Exit) - the movement keys
  step from either (as Secret's Move, SPEC 12). Matches DOSBox before and
  after a step north (mouse pointer aside).
- **v0.134.0 - Create New Character, Modify, Human Change** (the Project's
  claude/darkness_create_facts.md 40-47; the creation overlay, GAME.OVR
  0x140E0 on). Its races in its order (Elf Half-Elf Dwarf Gnome Halfling
  Human), its words; the races' effects in its order; 1,500,001
  experience (two classes - and the magic-user / thief - 750,000; C/F/MU
  and F/MU/T 500,000) trained silently to its level; a single class's age
  10 years more; 200 platinum; no first magic-user spells - its book by
  its slots at the save (`create::dk_mu_book`: spell levels 1-3, lists for
  4th-7th level slots, all with a 9th); the first icon by race / sex /
  class; the **starting kit** at the save (`create::dk_kit`: the program's
  DS 0x9B7 item numbers by kind - fighters, thieves, clerics, magic-users -
  their ITEM0 rows, identified, readied but the 4th, 50 arrows / darts).
  Its questions start on Yes, the name is typed white a column on, "Save
  NAME?" over the icon screen. Modify: experience exactly as made, "Modify
  : Add Subtract Keep Exit" in Secret's places, a "*" by a changed stat,
  its own hit point bounds (`dk_hp_least` / `dk_hp_most`) and Keep's
  rolled figure. Human Change: the slots, memorized places and best levels
  cleared, the paladin's / ranger's effects moved. Secret's characters'
  hit points as its converter recalculates them (`create::dk_con_recompute`
  - Malachite 61, as DOSBox). Checked against DOSBox (EGA): the four lists,
  the sheet, the name, Save, Modify pixel for pixel (mouse aside; the
  rolls differ); a magic-user's record and items byte for byte but the
  rolls; Modify's bounds 36 / 69 and Con 15 / 14 58 / 47. Sweep's
  `behave darkness` (-DBEHAVE_DARKNESS, GAME=4): 2,072 creation cases,
  2,142 Modify bounds, 300 recalculations, Human Change - 0 failed.
  Not yet: its icon editor's pictures (CHEAD / CBODY are VGA - with the
  fights' icons).
- **v0.135.0 - shops, temple, treasure, vault** (the Project's
  claude/darkness_shop_facts.md). SHOP n's goods (DS 0x17 + k, ITEM0 rows
  1-based), prices in platinum paid from the buyer's own platinum then the
  counter's (zeroed as a shop opens), one menu string with words left out,
  Buy / Sell / Id (20 platinum) / Take / Pool / Share / Appraise (the value
  itself in platinum); Darkness's own questions start on Yes, the temple's
  and treasure's on No. The temple: Heal View Repair Exit, all free, its 11
  cures (Restoration last), Repair the whole party (cures, raised, stoned,
  levels, the stats recalculated - Abagail 92 -> 94, Paine 96 -> 98 as
  DOSBox). The treasure: PIC 129, Take's coins jewelry first. The vault:
  VAULTx.DAT a save slot's, TMPVAULT.DAT while playing. Checked against
  DOSBox (EGA) screen by screen (mouse pointer aside). Not yet: the
  treasure-only result screen (with the fights), Restoration's cheapest
  class, Remove Curse's words, Vault Items' way back.
- **v0.136.0 - fights** (the Project's claude/darkness_fight_facts.md
  F1-F14). Monster records and items, LOAD MONSTER's difficulty and its 48
  monsters; the VGA combat pictures in their EGA colours with a
  see-through plane; DUNGCOM / WILDCOM backgrounds, CHEAD / CBODY party
  icons, COMSPR numbering; the fight menu on two rows (`text::Menu`);
  SETUP MONSTER's sides; spells (Secret's workings, Darkness's words), the
  dragons' breaths, morale; the blow rules (+1 / +2 weapons, half damage
  under +3 / +4, piercing / crushing, the rakshasa's spell immunity, fire
  after a hit); experience (a platinum piece 2 points, script places 0x1E
  / 0x1F), the treasure-only result screen (the debug treasure 127,966
  each as DOSBox). Checked against DOSBox (EGA): the frame, panel, menu
  rows, icons, placing pixel for pixel; arena fights won to the end.
  Memory: the biggest test fight (`GAME=4 SAVE=A CHOICES=0 RUNAT=85BB
  FIGHT=1`, 30 monsters) peaked at 169 KB - over the 150 KB budget; since
  the fight's arena (after v0.136.0: the script's code parked to
  `_CYD/CODE.TMP` during a fight, its memory and the 3D view's past the
  field's tiles holding the fighters and pictures; the background picture
  dropped while parked; monster groups, spell names and fighters smaller)
  150,755 bytes (Curse 132,315, Pool 132,931). Since the shared monster
  records (branch darkness-fight-rules): a LOAD MONSTER's copies share
  its group's record (`combat::Group::rec`) and each keeps only the bytes
  it changed (`combat::Monster`: up to 24, past them a whole record of
  its own; its effects a block grown as they come, up to 12) - a
  fighter's record is a `combat::Rec` (a party member's own bytes or a
  monster's) - 140,959 bytes (Curse 128,363, Pool 129,861); the fight
  logs and snapshots are the same as before (seeds 1-4, 7).
- **The fights' missing rules** (branch darkness-fight-rules; scratch
  facts /tmp/claude-0/dks_rules/facts_rules.md R1-R16, for the Project's
  Darkness fight facts). Turn Undead: its own table (DS 0x09FB, 11
  columns, rows 0-13) and rules - the cleric's level or the paladin's - 2,
  the area's penalty (script place 0x0F), the highest type first, D*
  1d6 + 6 (`turn_undead_dk`). The 6th-9th level spells: Blade Barrier
  (knives on the ground, 3 rounds a level, 8d8 - a save only at the
  cast), Energy Drain (one level), Destruction, Mass Charm (Hit Dice up
  to 2 x level), Otto's Irresistible Dance (lost turns, then AC 4 worse),
  Power Word Blind / Kill, Meteor Swarm (four meteors on the aimed
  square's diagonals), Monster Summoning - at every fight's start 10
  monsters of the MON block the frame style picks wait out of the fight
  (status 9, `load_reserve`), 2 a cast join the caster's side next to a
  fighter (`combat::add_fighter`). Restoration and Resurrection are camp
  spells (not in a fight). The monsters' abilities: dragon fear (at the
  set-up and each round's start: a save at -4 or terrified, -2 to hit and
  damage), Kalistes' six weapons by blow number, vorpal blows (17+),
  blessed bolts, the paralysing and vampire gazes, gaze-proof, the
  beholder's rays (Curse's, Darkness's words) then Fear / Slow / Sleep,
  immune to the disease. The bulette's handler never takes in the
  original (its attack count is written over right after) - the engine
  the same, its leap only with Game Fixes (SPEC 12). The area spells' burst plays sound 11 again where it
  lands; the Aim and Speed menus' own words (checked in DOSBox: "RANGE =
  0", "AIM: NEXT PREV MANUAL CENTER EXIT" starting on the fighter itself,
  "GAME SPEED: (4) FASTER SLOWER EXIT"). Checks: sweep's `behave
  darkness` with ONLY= turn, spells, abilities, blows (oracle
  /tmp/claude-0/bt/oracle_darkness_fights.txt from scratch
  `dk_fight_oracle.py`). Memory: the budget fight 145,404 bytes (the
  reserve's 10 monsters ~4 KB; Curse 128,499, Pool 129,997).
- **Darkness's own level drain** (branch darkness-leftovers; scratch
  facts /tmp/claude-0/dks_left/facts_left.md L1 / L2; its GAME.OVR
  0x1CF3B): Energy Drain and the drainers 0x65 / 0x66 go through
  `combat::Battle::dk_drain` to `create::dk_drain` - the class with the
  highest level (ties: the one whose level started at the least
  experience), the best levels / experience / HP remembered (the record's
  0x15F / 0x176 / 0x17A), the experience halfway into the level below,
  that level's hit points taken by the hit point routine (its roll, the
  Constitution's part, never below Modify's most), "gets drained", then
  "dies from drainning" (no level left or HP max 0: gone) or "collapses
  from drainning" (0 HP: unconscious). Energy Drain stays one level (Tom,
  2026-10-23: as the original). Checks: sweep's `behave darkness` ONLY=
  drain (400 oracle cases from scratch `dk_left_oracle.py`, Energy Drain
  in a fight).
- **Spells cast in camp** (branch darkness-leftovers; facts L6): the
  camp lets through the spells whose row's targets byte is above 0 (64:
  Knock and Cloudkill are not, whatever "when" says) and casts them with
  their handlers' workings and words (`kDarknessCamp`, Secret's shapes in
  `spells::cast`): the cures say "is Cured" for each effect they take
  away (its E2:6B) - Cure Blindness then "can see", Cure Disease then "is
  cured", Heal its three; Raise Dead (Constitution - 1, its hit points
  worked out again, 1 HP), Resurrection (the dead only, all hit points),
  Restoration (`create::dk_restore`: a drained level back with its share
  of the best hit points and experience), Protection from Fire (a ranger
  its own effect, others Resist Fire's); the time routine's rolled times
  (Mind Blank 1440). Checks: ONLY=camp (oracle: the program's rows and the
  handlers' own words, Restoration worked out in scratch). On screen as
  DOSBox shows it (Neutralize Poison on Dominic, save A: pixel for pixel):
  "NAME casts" with the name in cyan and the menu line left up, the camp's
  picture in the view while it asks whom, each result as the name (cyan)
  on a line of its own and the words under it.
- **The fights' smaller gaps** (facts L7): the gazes (stone, confusion,
  paralysis) fly the lightning's picture (COMSPR 5) without its sound; the
  vampire's the spell's at 50 a step; Kalistes' blow shows its weapon and
  "+4" in the panel's weapon rows (23-38 x 7-9); the beholder's rays go at
  its own pick (a random enemy in sight, kept while it stands).
- **The menus' highlight** (facts L8): Darkness's menu routine keeps one
  place for all menus; the camp, Magic, View, items, shop / temple,
  treasure and exploring menus keep their own, Rest, Take and the spell
  lists start on their first word, the rest where the last menu was left
  (`play::hl_own / hl_first / hl_inherit`, the place following each tap);
  "Lose it?" starts on Yes; the party menu's Drop asks "Pick Character
  Select" first. Checks: ONLY=menus.
- **The outdoor field** (facts L9): Darkness's own builder
  (`combat::build_outdoors_dk`: plain grass, a river with fords when the
  area's script place 0x33 says so, trees and logs, scattered ground - by
  its fixed terrain flags) in place of Curse's, whose values its ground
  table read as river everywhere (the overland arena had no room for the
  monsters); after an overland fight the map comes back (not Curse's
  wilderness picture). Checks: ONLY=field.
- **Alter and the icon editor** (scratch facts
  /tmp/claude-0/dks_alter/facts_alter.md, for the Project's Darkness
  facts; its camp overlay GAME.OVR 0xDCC8 +0x172B, the editor 0x17E16).
  Alter: no prompt, "Order Drop Speed Icon Level Exit"; Order's and Speed's
  menus are words of one list each (`alter.order_list` / `speed_list`:
  "party order " Select / Place + Exit; "game speed: " Faster above 0,
  Slower under 9, Exit), "Game Speed (0=fastest 9=slowest) = n" (row 18),
  "NAME" / "has been selected" (rows 18 / 19); Drop does nothing with one
  member, else "Pick Character Select" (`alter.pick`) then the party
  menu's own Drop ("Drop NAME forever?", "Are you sure?", both on No;
  "You dump NAME out back." / "NAME bids you farewell." - their files
  deleted - or "NAME breathes a sigh of relief." on the menu line); Level
  1-5 (`level_base`). Its menu routine keeps the highlight's place from
  one menu to the next (DS 0xAAE5; `alter.kept_highlight`): the Alter
  menu its own (Order first), Order / Speed the word picked, the editor
  the place before it (from Alter: Icon's - Size lit; from creation:
  Reroll's answer). Exit: the camp, its text window empty, Alter lit. The
  editor: its five menus, the colour-part and size menus whole lists a
  word is left out of (`alter.icon_lists`: Hair / Face, the size the icon
  has), "old", "ready   action", "new", "is this icon ok?" on Yes, the
  grey squares COMSPR 15's picture under both poses (`alter.icon_box`;
  the gallery's cells too); after it the camp screen with its text window
  empty. The party menu's Drop now has its last four words. Checked
  against DOSBox (EGA) pixel for pixel (the mouse pointer and the playsim
  run's place / time line aside): every Alter screen, Drop's questions and
  messages, the editor through 29 steps (parts, colours, size, Keep /
  Exit, another pass), from creation and its "is this icon ok?".
- **256 colours on the boards with PSRAM** (Tom, 2026-10-12; scratch
  facts /tmp/claude-0/dks_vga/facts_vga.md): `play::canvas_depth` - 8 for
  Darkness where `plat::vga_screen()` (BOARD_PSRAM and PSRAM found; the
  playsim's VGA=1), the viewer makes the canvas so for the Play Test
  (`frame::set_depth(8)` sets `Canvas::vga`; short of memory: EGA). On a
  VGA canvas every VGA block draws its values (`draw_vga_block`,
  `draw_dk_anim`, layout / view3d / the fight's loaders - a byte a pixel:
  `World::vga_px`, `back`, `px8()` pictures) and its palette entries go
  to the screen as it's shown (`pic::VgaPalette`; play's `Vga`: `now` =
  the DAC, `vga_take` / `vga_send`), as the original's VGA mode
  (darkness_facts.md 7 5.1): BORDERS 16-31, the walls 32-143 and the
  background 144-175 kept and sent again when the 3D view is drawn
  (after a picture or a fight), the titles all 256 (16-31 again after
  them), PIC / BIGPIC 32-255, sprites 176-255 only, the fight's ground
  32-63, COMSPR 64-95, the party 96-143, monsters 144-255; the frame's
  colour 13 drawn (EGA leaves it out). Party icons: the head's pixels
  that aren't see-through replace the body's, then values under 16
  recoloured (GAME.OVR 0x10F8F; img 0x1C30+0x18B0). Colour cycling: the
  program's table (DS 0x0CB0, `profile::cycle_facts`: PICs 7, 128, 133,
  136, 137, 139, 142, 149 and BIGPIC 240-246), each range turning one
  place every speed x 5 / 100 s while the picture shows. `play::palette`
  hands the 256 colours to the front end. Checked pixel for pixel against
  DOSBox in VGA (POOL4.CFG V; the mouse pointer aside): the three titles,
  the party menu, the docks' 3D view, Rolf, the debug arena's picture
  with its cycling, sprite (middle range), fight start (party icons,
  turn box, frame), a monster (CPIC), the results and the view after the
  fight, the overland (BIGPIC + marker + cycling), the icon editor.
  The 4-bit path unchanged (Curse / Pool / Secret / Darkness EGA
  snapshots identical; CANVAS8=1 now draws Darkness in EGA too); the
  budget fights 128,505 / 129,969 / 145,337 (+6 bytes); classic static
  RAM +24 bytes. The VGA budget fight: 236,963 bytes at its highest
  (the 64 KB canvas, 16 KB tiles, the fight's 40 tiles 23 KB - each 576
  bytes, so internal RAM -, the 3D view not parked) - PSRAM boards only.
  The canvas parks to the card through a 2 KB internal buffer (the S3's
  SD/MMC DMA rule). The Look / Walk tests stay in EGA.

The ending movie (v0.212.0, Tom 2026-11-22: "fix the final cinematic to
match the DOSBox behavior"): block 75's PROGRAM 1 (OpSet `program_movie`,
Wait::Movie) plays the player's FINAL.ACF / FINAL.BMA as VACE.EXE does -
the original saves, exits 0x17, CONTROL.EXE runs "vace FINAL" and the game
again at the script after it. `engine/vace.*` (facts: the Project's
claude/vace_facts.md): the ACF's colours, rates, frames, song and fades;
the BMA's chunks of line-coded frames; the step 261 / rate ticks of 72.82 Hz
(62 / rate of 18.21 Hz with Game Sound Off); VGA.DRV's fade (a retrace per
step, the colours on screen) on the 256-colour canvas; on the classic
boards EGA.DRV's look - each colour a checkerboard of two EGA colours,
the dissolve in a 17-bit register's order; song 3 (P3.SMS = MUSIC.DAX
block 3). Keys as VACE's (v0.226.3): its key check answers only after an
ACF record 13 (14 / the start: off) and a key pressed meanwhile waits in
the BIOS and ends the movie once they're on - FINAL has only a 14, so
nothing ends it in the original. Ours (Tom, 2026-11-28; SPEC 12): a second
tap ends the ending, the first ignored so a stray tap doesn't lose it. Then the game's colours back, the screen drawn
again, the script on. Checked against VACE in DOSBox frame by frame, VGA
and EGA (tools/devkit/vace).
**The intro** (v0.226.3; Tom, 2026-11-28: "what the game does in DOSBox"):
START.BAT's CONTROL.EXE runs "vace <mode> INTRO 1 <sound>" at every start,
before GAME.EXE - so Play opens on INTRO.ACF / INTRO.BMA (song 1, 14
sequences, ~89 s; the SSI logo, Bane's audience, "DO NOT FAIL ME!"), then
the titles. Keys count after the logo's fade (its record 13): a tap during
the logo ends it there (DOSBox: Escape at the logo - the logo, its fade,
the titles). No intro files: straight to the titles.

## 6e. Gateway to the Savage Frontier (Tom, 2026-10-23: started after Darkness)

**Its VGA mode** (v0.254.0, Tom 2026-11-30: "finish it"; facts the Project's claude/gateway_vga_facts.md,
checks tools/devkit/gwvga/check.sh): on a 256-colour screen (`plat::vga_screen()`: the PSRAM boards, the
PortMaster port, the Android app - as Darkness / Treasures / Queen; the classic boards keep the EGA mode)
Gateway draws as the original with GAME.CFG's V: its pictures' raw values (`pic::sf_vga`, `sf_row8`; the
wall tiles a byte a pixel in `TileSet::vpx`), 0-15 the EGA colours, 16-31 from the block drawn last (its
24-byte part: byte 3i + k's low nibble channel k of colour 16 + i, the high nibble of 24 + i, x 4 - an Amiga
palette); 16 and 17 never from a block (the program sets them once - read from the player's GAME.OVR,
profile `sf_vga_fixed`); the frame's value 13 drawn; in the wilderness every view pixel of value 29-31 steps
down one, 29 to 31, each time more than a quarter second has passed (GAME.OVR 0x45280 / 0x46434, VGA only -
the water flows; `gw_water_tick`); under water a fight's colour 8 is the program's own (`sf_vga_water`). Its
own palette store (`gwv`), never `vga` (that one means Darkness-type pictures to the fights and screens).
Checked pixel for pixel against DOSBox VGA: TITLE 1, 3, 4, 5, the version line, the start's 3D view, the
camp fire's frames, the wilderness and the water's steps; the fight's field = the EGA fight's (16-colour
blocks). Not seen in DOSBox: a fight in VGA, the title's fades (EGA has none; the engine shows none).

**Its own rules where its code differs from Curse's** (2026-11-29, GAME.OVR
routine by routine against Curse's - tools/devkit/tools/ovrmatch.py): a flask
of oil's blow is fire (0x16281); one standing in a stinking cloud or a
cloudkill as a round starts casts and uses nothing that round (0x16035); a
spell aimed 3 (Prayer) goes to the caster's whole side, none picked
(0x1850E); Strength gives a fighter, paladin or ranger d8, a cleric or thief
d6, anyone else d4 (0x3798B); Raise Dead also takes the poison's slowing and
damage, and one dead by poison loses no Constitution (0x3946B); Dimension
Door frees one a stirge holds (0x399CD); Fear leaves a holder of the death
ward (0x85) unaffected (0x39B81); Dispel Magic never takes the engulfed /
held fast effects 0x0D / 0x3A (0x37FF3); Ready on a scroll does nothing
(0x2F1C1). Its camp's **Fix** (0x2158D): "Nothing to fix" with nothing to
do; else a rest of the healers' time (Curse's 4 / 6 hours + 15 minutes a
slot level) scaled by lost / their healing, plus 15 minutes a level of every
spell still to be memorized or scribed, plus 45 minutes a turn for those who
know Cure Disease to cure the diseased (a day when no one can heal and
nothing is pending); after it the diseases cured, the healing shared, and
another round while hit points are lost or spells pending, up to 4.
(`Facts::gw`, `Layout::gateway()`, `spells::fix_plan_gw`.)

**Leaving** (v0.227.0, GAME.OVR, DOSBox): the party menu's Exit asks "Quit to
DOS " and, not saved since the menu's last choice, "Game NOT saved.  Quit
anyway? " - No opens Save Which Game and then the party menu again; the
camp's Save asks "Quit TO DOS " after the save (or its Esc). These and the
party menu's / Alter's drops and the temple's "cure anyway" start on No
(its question routine 0x116:0x3E), its other questions on Yes. Darkness
the same, but its No saves and then quits (SPEC 6d).

**Under water** (v0.196.13-16; the Dark Queen has its own, its game byte
0x3C - `Battle::underwater`): Gateway's script word 0x4CF7 (its game
block's +0x3EE, set by ECL2's fights) = `Battle::gw_water` - nothing
shoots, the computer never readies a missile weapon, Fireball / the item
fireball "Nothing Happens.", colour 8 blue, "The water clears a
little...", no tables and chairs (GAME.OVR's eight tests).

Facts in the Project's claude/gateway_facts.md (from the player's GOG
files, its program and the original in DOSBox, EGA; nothing from the game
in the repo). Its program is Curse's one step on: GAME.EXE (EXEPACK, data
segment at image 0x4C70; run as `GAME UseStart`) + GAME.OVR (51 overlays),
422-byte records, Curse's words and tables at other places. Areas 2-6
(ECL2-6 ...) and shared files without a number (PIC, BIGPIC, WALLDEF,
8X8D). Built a chunk a commit, Play off its page until it plays
(`variant.unfinished`).

- **The profile, pictures, title, party menu.** GAME.EXE (36,603 / 41,168
  bytes) is recognised. Its pictures are its own format (`variant.sf_pics`,
  picture.h): the 4-bit header's first 9 bytes, a flags byte and its parts
  - an EGA colour map of 32 nibbles among them - then five bit planes a row
  (5 bits a pixel, drawn through the map; a picture without a map uses the
  last one read); its animations the same a frame, frames past the first
  XORed with the first. `pic::draw`, `read_frame` / `begin_frames` /
  `next_frame` and the animations read both formats. Its frame is Curse's
  tables with the tiles from 20 (`variant.frame_base`). The title: TITLE 1-5
  (Beyond, SSI, Forgotten Realms, the game's, the credits - a picture),
  3 / 3 / 10 / 20 / 20 s, then "Gateway v1.2 " "Play Demo". The party menu
  from row 15 (`variant.party_menu_row`), 14 entries (Icon Select;
  "initialize JoyStick/Mouse" - its key is J, left out as Secret's). The
  title pictures, the version line and the party menu's frame, prompt and
  lines match DOSBox's EGA screens pixel for pixel.
- **The 3D view, Begin, the scripts' calls.** A family's file without a
  number first, then the area's (`variant.common_files`: PIC, WALLDEF,
  8X8D ...). Its big wall sets (210 tiles) keep their own tile numbers
  (`variant.per_set_walls`, `World::per_set`, tiles past 70 on the heap -
  let go while a fight parks the view); value 13 stays see-through through
  its pictures' maps. Its frame's joint pieces where bars meet
  (`layout::Tables::joints`). CALL 0x809 ("Press Enter to continue.") and
  0x80C (Yes / No into 0x7F79); its '~'-marked menu words (`Menu::marked`);
  its text windows let a word's space hang past the edge
  (`text::set_hanging_space`); the party menu from row 23 - lines (12-15),
  Icon Select (the icon editor), no Add past 6. Loading a save made by the
  original (Curse's format), Begin into Yartar (PIC 5, the texts, the
  prompt, the room at 1,10) and the start room's view match DOSBox.
- **View, items, character rules, creation.** View Character in its own
  layout (`layout::character`: bars at rows 8 / 16 / 20, the split column
  from DS 0x16C8). ITEMS.1's rows are 24 bytes (`items.types_stride`).
  Curse's rule tables at Gateway's places; a new character has 3,000
  experience shared by its classes and 35 platinum (`create.start_xp`,
  `platinum`). Its questions start on Yes, a few with a yellow prompt
  (`ask_yellow`); "Reroll stats?" on No.
- **Party menu, training.** A member's functions ask "Pick Character
  Select Exit" first (`party.pick`); training asks who pays its 1000 gp
  when the trainee can't (`party.who_pays`).
- **Shops, temple, magic, camp.** Their menus built from words that apply
  (`kGatewayJoined` + `keep_words`): the shop's Items (the items screen,
  Sell / Id / Trade, back to the shop), the temple's Heal list with its bar,
  the price in the text rows. Magic's headings "1st Level Magic-User
  Spells" (`magic.kind_names`, `heading_word`), lists starting on their last
  spell, "to memorize" shown before the question. The camp's picture (PIC
  29), Alter with Level. All match DOSBox's screens.
- **Fights.** Curse's rules and tables at Gateway's places, Darkness's
  two-row menu shape, the field's pictures drawn with 0 and 8 swapped
  (`variant.field_swap`; the icon editor's 8 black, `eight_black`), the
  treasure's picture (PIC 1) and menu. A fight's screens, pages and
  results match DOSBox. The budget fight (`RUNAT=91B1 FIGHT=1`, 6
  bandits): 137.4 KB at its highest; 30 goblins (MONSWAP=6:8:30, 22
  placed): 135.9 KB (sounds included).
- **Behaviour checks:** sweep's `behave gateway` (-DCYD_TEST_HOOKS
  -DBEHAVE_GATEWAY, GAME=8; ONLY= create, menus): every race / class /
  alignment / sex made with the dice high and low (experience, platinum,
  levels against the program's class records) and the shop's, temple's and
  treasure's menus in every state, against a scratch oracle from the
  program's tables and overlays (`oracle_gateway.txt`, never in the repo).
- **The wilderness** (area 6, area word 0x4BE6 = 0; `variant.tile_wild`,
  `gw_wild`): the view window shows 11 x 11 squares of the region's map
  (kept inside it), each GEO plane-0 byte a tile of LOAD PIECES' three 8X8D
  sets (tiles only, no WALLDEF), the party an arrow; LOAD FILES loads the map
  outdoors too (`OpSet::files_outdoors`); "Move Cast View Encamp Search
  Look", the move mode's "Move (Use arrow keys):" (`variant.move_prompt`).
  Its step scripts read the way ahead (area word 0x4CF6, `gw_way_ahead`)
  and the ground ahead through CALL 0xC01E / 0xC01A, which take the
  square's values at once (`OpSet::step_square`, `Host::square`); a step
  out of a square there follows the side's door state alone. A save made
  there loads back into it. Script address 0x03B2 is the facing as C04D
  (`OpSet::facing_alias`: the gate a city is entered by). The move mode
  stays on through the scripts' messages, with its prompt in 3D too.
  Matches DOSBox pixel for pixel (the map, the arrow, the position and
  clock, the move mode's line) along the same walk and back into Yartar
  (0,7 E at the west gate); encounters and outdoor fights run (the
  snakes' fight 129.3 KB at its highest, its sounds included). Open: after the wilderness's
  start the original has MERL selected, the engine ARNOLD.
- **The vault** (Yartar's, 9,5: SAVE 1 [4CFC] + COMBAT as Secret's;
  GAME.OVR overlay 0x4E7F): the treasure screen under the keeper's head and
  body over what VAULT.DAT in the save folder keeps (7 coin counts, 63-byte
  items; `vault.<slot>` with each saved game, as Darkness's), "Deposit
  [Withdraw] [Vault] [Pool] [Share] Exit" (`vault.menu6`): Deposit = View
  with Deposit in Drop's place, Withdraw = Take, Vault = the selected's
  items, Pool / Share. View's coins are picked on its money panel (as
  Secret's), its question green, the panel's " Select" (`coin_select`). A
  head or body picture's raw 13s go through its colour map
  (`pic::sf_keep13`). Every vault screen matches DOSBox pixel for pixel
  (deposit, withdraw, share, the file's bytes).
- **Sounds.** DigPak samples as Darkness's (`sound::Clips`): ZOUNDS.DAX
  block n = effect n, 2-12 (`to_block` 0), each at its own rate from the
  program's table (DS 0x1794: 4,000-9,000 Hz; `rate_table`), 3 and 6 played
  as 9 (`as_nine`); the program's numbers are Curse's (steps and turns 10,
  hit 7, miss 9 ...). A script's CALL 0xB200 plays the effect 0x03DE holds
  (`OpSet::sound_word`; 0x80 up is music - its scripts never ask for it;
  the title's song 1 plays, 5b).
- **The journal.** The Steam / SNEG release's companion (GBC/Games/08.
  Gateway to the Savage Frontier/Game.dat in the game's folder) makes it
  with the existing code (62 entries; checked on the GOG companion's copy of
  Game.dat); its "...AS JOURNAL" "ENTRY #32." mentions are found. The GOG
  release: its PDF's entry table (v0.142.0: 62 entries; the Introduction as
  entry 'I' 1 since v0.146.0 - Treasures' too).
- **Music** (2026-11-14): MUSIC.DAX's one song at the title (its setup's
  Music On = Settings' Music), rendered by the scan (5b).
- **The behaviour pass** (2026-10-24; checks: sweep's behave parts with
  GAME=8 - classes, saves, spells, items, events, monsters, gateway):
  training by its level caps (DS 0x1498) and race limits (the party list's
  magenta, the hall's), its words for Curse's spell tables, Strength in
  fights, Blink in camp, a fighter's weapon its last readied one, FIND /
  DESTROY ITEM by name words, EXPERIENCE (0x41), CALL 0x80F's coins traded
  up, Modify on a new character (experience 0 / 3000 / 1000 / 1500); its
  fights' effects (`combat::Facts::gw`, its check lists and handlers): the
  deadly poison after attack 1 only, the paralysing bite after either, the
  held losing spells too, engulfing on a d10 of 4, the hug never on the
  held, the stirge, squid, harpy, mummy, Vaalgamon, the black dragon's
  surrender (area word 0x4D03), the Icewind Dale / Glacier / stonecutting
  words, skeletons, holy water, boulders, the boar, Mirror Image on blows
  and hostile spells. The save folder is GAME.CFG's first folder line (the
  SNEG copy's GATEWAY/SAVE: its 12 ready-made characters in Add; neither
  release has a saved game). The start's "introduction to your journal"
  opens the journal's Introduction (the table's kind 'I').

**Maze fights** (v0.205.1; Ascore's arena, its block 27): the script
sets its word 0x4D01 = 1 (game block +0x402) and the program then
(GAME.OVR, each a `cmp word [es:di+0x402]`): doesn't end the fight when
no enemy is left (0xBB6C / 0xC71A - over when no party fighter stands, a
member has left, or 15 rounds pass without an attack; no "Continue
Battle"); tells so as the last enemy falls - "All enemies destroyed.
(more)", "Continue through the (more)", "maze off any map edge. (more)",
a key each (0x4A87F; the last one run off: "No enemies remain here.",
0x3C0FF) - `profile.fight.maze_words`; asks no "Flee" at the edge
(0xCA1E); ends it as the first member of the party's side gets away
(0x16F1A: DS 0xA247), and leaves the party FACING the way kept in word
0x4CF9 (0x86C0; set by every runner in every fight, 0x16EF6 - a slanted
step by where the runner stood, 0x16D9E). The script reads the facing:
north the next room, east another, the rest Vaalgamon's "run away" and
out; the last fight's north is the ending. Trolls get up again, so there
the way on IS the edge. (The original also keeps the fallen in the party
when such a fight is fled, 0x74AB - what the engine does with them after a
flight is unchecked: TODO.) `Fight::maze`, `party_left`, `maze_tell` in
play_fight.inc. A maze fight's field is centred on the square the script
sets (words 0x4CFE / 0x4D00, GAME.OVR 0x10C35) with the party at its own
square from there (0x107EB) - so it starts on the field's last rows, the
map's walls round it as everywhere (v0.234.0; before, a field that "ended
at the map").

**The ending** (v0.205.1): PROGRAM 8 (handler 0x3FA0) calls the show at
overlay 0x2CF74 +0x3AB and comes BACK - `program_ends` false: the frame
with its bar on row 19; BIGPIC1 0x7E, then 0x7F, then 0x80 / 0x81 / 0x82
/ 0x83 set into it at cells (1,1) (1,9) (26,1) (20,9), colour 13
see-through; under each four lines of the overlay's own words (green,
rows 20-23) and a key; the screen cleared. The script then shows "Victory
is sweet", takes Krevish out of the party and goes to Yartar - the game
goes on. `profile.won` (text, bigpic), `gate_show_page`.

**NPCs' pictures**: an NPC from the monsters' file keeps the picture's
number in its record's body byte as well as at 0x126 (Krevish 60) - drawn
with CPIC's block (`npc_own_icon`), as a body of 0 always was.

## 6f. Treasures of the Savage Frontier (2026-10-23: started after Darkness)

Facts: the Project's claude/treasures_facts.md (the survey) and
treasures_port_facts.md (the port; scratch until synced). It is the
Darkness engine a year on: GAME.EXE (EXEPACK, 71,971 / 78,976 bytes,
data segment at image 0xC3E0) + GAME.OVR (38 overlays), Darkness's file
kinds, 510-byte records, .PTY saves, VGA pictures with their EGA nibbles
(its own EGA mode on the classic boards, 256 colours on the S3 / C5).
Game number 9 (playsim / sweep GAME=9); `variant.tr`. Its rule tables
are Darkness's byte for byte at other places (the profile's offsets).
Playable (2026-10-24, branch treasures-finish: Play on its page).

- **The profile and scripts.** Its scripts: Darkness's opcodes plus 0x42
  LOAD 3D (a map and three wall slots), 0x43 FIND ITEM and 0x44 DESTROY
  ITEM (type and three name words); a 14,001-byte script buffer
  (`ecl::new_game_state(cap)`, `profile::code_cap`); SHOP 1-16 as runs of
  item codes split by 0xFF; END clears the text window (`OpSet.tr_ops`).
- **The wall slots** (op 0x42): each slot its own WALLDEF1 block and
  8X8D1 tiles (tile = slot << 8 | n), kept in one compact pool.
- **The frame**: BORD.DAX - block 0's tiles, block 7's pieces (four
  screens: exploring, border, border + bar, fight), the lattice round the
  view (BORD 3 / 5; the overland's parchment BORD 4 / 6), the font (BORD
  8's 64 glyphs), "%X" colour codes in printed text, a five-line text
  window 9 pixels a line. Menus show only their enabled words (the
  camp's lone "C", the fight's "Z" hidden).
- **Characters**: Load / Add from Gateway's folder (`earlier()`:
  Gateway's .GUY / .SWG / .FX and saved games; coins but platinum gone,
  races renumbered, flags 2); a new game's defaults (game bytes 0x26,
  0x21, 0x38, 0x52, 0x54, 0x11).
- **The overland** (game byte 0x3F): an 11 x 11 window of its OVER.DAX
  map in the view with the party's arrow; the demo (ECL1 block 4).
- **LUCK.DAX**: PROGRAM 3's news pages, the camp's Crown (PIC 130 and the
  same text), the romance at camp (LUCK 101-117, Accept / Reject), the
  lucky paper (LUCK 51-61, letters by the crystals held), the crystals
  in the camp's text; PROGRAM 4 (the passage: the party heals as Fix).
- **Fights**: the ground (DUNGCOM by game byte 0x51 or slot 0's block),
  the weather (game byte 0x52: snow / rain cut everyone's moves to 3/5
  / 2/5 and say so), no summoning reserve (Monster Summoning goes
  unanswered, as in the original).
- Checked in DOSBox (EGA) pixel for pixel: the party menu, Load, the
  start's screens, exploring, the area map, the camp, View and Items, the
  demo's overland and event pictures, the fight's frame. The behaviour
  checks: sweep `behave treasures` (-DCYD_TEST_HOOKS -DBEHAVE_TREASURES,
  GAME=9, CACHE=_CYD/<folder>; Darkness's checks with oracles read from
  Treasures' own program in scratch): 155 pass. Its budget fight (save
  A's RUNAT=874D FIGHT=1) is within 150 KB.
- Old age: a fight in which someone aged (haste) ends with the race's
  greatest age checked (its program's table) - past it, death with the
  original's sentences; within ten years "is looking very old".
- **256 colours** (PSRAM boards): BORD 1's red parchment (320 x 192) is
  the canvas's background - the original's VGA clear (img 0x187B) puts it
  back wherever text or the window clears; it is freed for a fight and
  read again after it. VGA text: the glyph's ink, a black shadow (BORD 8's
  own shade pixels), the parchment between. The position line waits for
  the first 3D view; the overland's seasons: OVER 1-4's palette when the
  scripts write address 0x41. EGA (classic boards): black, as the
  original's EGA mode. Checked in DOSBox (VGA) pixel for pixel.
- **Time and age**: the clock's years are checked only at 100 - then
  everyone (the dead too) is a year older and the years go back to 0
  (DOSBox: 99 years 11 months 29 days 23:00, a 2-hour rest - 120 became
  121). Game Fixes: a year older each year. The old-age check after a
  fight runs when someone aged (the clock or haste); Darkness the same
  (its program at ovr 0x864B).
- **The camp's picture**: game byte 0x4F's PIC block, else 128 (the
  scripts set 132 in buildings); treasure: PIC 129 always.
- **Settled** (the Project's treasures_finish_facts.md): LUCK 51-61 are
  only the lucky papers' texts; a Gateway half-orc comes in as "Monster"
  (the original's converter); the class masks need nothing; the fight's
  "Z" is a developers' switch (TREASURE.CFG line 6 "S") - kept hidden.
- **Late-game checks in DOSBox** (edited save copies): the romance and
  Crown texts (the scripts' word wrap, a white press-key line), the camp's
  "Crown Ex", the lucky paper, old age's clock. Not reached there:
  PROGRAM 4 and the post-fight old-age sentences (the engine's are the
  original's strings).
- The journal: section 7. The copy protection is skipped as everywhere.

## 6g. Champions of Krynn (2026-10-24: started after the Savage Frontier)

Facts: the Project's claude/krynn_facts.md (the survey) and
champions_facts.md (the port; scratch until synced). The Secret engine a
year before: START.EXE (EXEPACK, 61,607 / 65,568 bytes, data segment at
image 0xBC60) + GAME.OVR, DAX files, 409-byte records (CHRDATAn.SAV /
.STF / .SFX), SAVGAMx.DAT as Secret's. Game number 5 (playsim / sweep
GAME=5); `variant.krynn`. Play on since 2026-10-24 (branch champions).

- **Screen**: Secret's bars frame with its own top row (DS 0x0E3A) - the
  three moons at columns 8 / 19 / 30 (phase + 10 / 6 / 14); the title
  sequence and credits box; one-choice menus "PRESS <ENTER>/<RETURN> TO
  CONTINUE"; party menu from column 9, "Pick Character Select Exit" first.
- **Records**: `party::from_krynn` / `to_krynn` (run tables); its seven
  races kept in `ext[kExtRace]` (Curse's numbers in the record); knight
  order, god, robe and the knights' / gods' spells 101-107 in ext; coins
  copper, bronze (silver's place), platinum, steel (gold's place - the
  prices' unit), gems, jewelry.
- **Rule tables** (`classes::Layout::krynn`): race-indexed by its own
  races, experience / slot rows by `xp_row` (the cleric's god, the
  knight's order, the mage's robe), alignments by class mask and the
  god's (`create::god_alignments`).
- **Creation**: Pick Race (seven), Gender, Class, Pick God (clerics but
  dwarves - Reorx unasked), Alignment; start levels / experience / steel /
  robe / order / race effects from its createPlayer; hit points by
  Secret's routine (knights as fighters, a neutral god's cleric one die);
  no silent training. Modify: its own starting figures, bounds and "Add
  Subtract Keep Exit".
- **Moons**: a day passing steps each (`OpSet.moons`; counters 8 / 1 /
  6 days); a mage's moon (its robe) gives 1 / 2 extra spells to memorize
  one phase from full / at full (`magic::moon_bonus`) and -1 / +1 to its
  saves new / full.
- **Knights**: Knight Change Classes (the party menu where training is):
  the petition to the Sword (3rd level, 12,000) / Rose (4th, 27,000) and
  the orders' least stats; Change - a level lost when short of the new
  order's experience for it (`create::knight_petition` / `knight_change`).
- **Overland** (area word 0x4BE6 = 0): the map picture with CURSOR.DAX's
  marker, eight directions, 12 hours a step.
- **Shops and the temple** open over the script's words (the outpost's
  "WHERE DO YOU WISH TO GO?" stays - DOSBox; `variant.shop_words_stay`);
  back from Buy / Heal the text area is clear, as the original's.
- **Fights**: its effect numbers (mostly Secret's), Done's Auto, the
  kender's Yell (taunts: they attack the kender), draconians dying - a
  bozak explodes (3d6 within a square, a save or stunned), a baaz keeps
  the weapon that slew it (a d20 at least Dexterity - 3) till the fight's
  end; a kapak "dissolves into acid!" (effect 0x46, GAME.OVR 0x12C1F): its
  square ground 0x1D for 1d6 rounds ("The acid drains away.."), 1d6 (no
  save) on whoever has a square in it as they step in and as each round
  ends (GAME.OVR 0x34F7F) - `combat::lay_acid`, `on_acid`, `acid_burn`.
- **Checks**: sweep `behave champions` (creation, training, Modify, the
  moons; oracle from scratch `champions_oracle.py`), saveload, events and
  monkey runs clean (knights' petitions checked too); budget fight (Throtl, AREA=2 BLOCK=34 RUNAT=8441)
  128.9 KB of 150.
- **Sound**: its effects are Secret's driver in START.EXE (segment 0x7E8:
  tables +0x4A8 / +0x550, 21 entries, byte code to +0x12C1 - 3.6 KB; the
  Tandy entries 0-11 Secret's byte for byte), Tandy or PC speaker as the
  others; its PlaySound passes its numbers 2-12 only (`Layout::last_id`).
  SOUND.DAX (one block) is the title's music - an event stream for
  Electronic Arts' player in START.EXE (seg 0x661) - and MIDI.DAX's five
  blocks that player's device drivers (C/MS, Roland LAPC, AdLib, Tandy, PC
  speaker); music only at the title: played since v0.199.0 (5b).
- **Journal**: the SNEG release's Gold Box Companion text (88 entries)
  works through `journal::make_gbc`; the GOG PDF (88 entries, 57 tavern
  tales) has its table since branch champions-finish (section 7).

## 6h. Death Knights of Krynn (2026-10-24: started after Champions)

Facts: the Project's claude/krynn_facts.md (section B) and
deathknights_facts.md (the port; scratch until synced). Darkness's engine
at its EGA stage with Krynn's rules: START.EXE (EXEPACK, 74,299 / 82,336
bytes, data segment at image 0xBCE0) + GAME.OVR (35 overlays), DAX files,
216-byte records + 220-byte spell parts (CHRDATxn.GAM / .WIZ / .JNK /
.EFF), SAVGAMx.PTY. Game number 6 (playsim / sweep GAME=6); its front end
`variant.darkness_files`, its rules `krynn_rules()` (Champions' and
`variant.dkk`). Play on since 2026-10-24 (branch deathknights).

- **Screen**: the outer frame with the three moons (Champions' place, its
  red moon drawn whole - `Tiles.solid`), 8X8D1 block 202's tiles (window
  25); title sequence (TITLE 1-4) and credits; party menu of 13 entries
  ("Knight Change Order" in Human Change's place); "Load from where?" -
  Death / Champions.
- **Records**: `party::from_dkk` / `to_dkk`; scripts' character codes
  read and written as whole fields; steel in the platinum place.
- **Rule tables** (`classes::Layout::dkk`): THAC0 to 19th, saves 90 a
  class, class records 204 bytes (experience to 18th - the thief's -
  gains from + 0x3C), eleven experience rows (paladin 10), spells in
  Secret's shape (114), paladin / ranger slot tables, race level limits
  (training while the limit is above the level).
- **Creation**: 210,003 experience shared (rounded up), trained silently
  under the race's limits; no race adjustment of the rolls (as Champions:
  SPEC 12); seven spells for a
  magic-user; 500 steel; questions start on No.
- **Import**: Load and Add from Champions (its SAVE folder on the card;
  the record re-laid as the original, the age held under the race's
  limit).
- **Knights**: Knight Change Order - Sword (3rd, 12,000) / Rose (4th,
  27,000), the stats DS 0x05A4 / 0x05AA; the order's name "knight of the
  " + sword / rose; a level lost when short, past 9th 2 hit points.
- **Fights**: Champions' effect numbers, Darkness's 13-word menu with
  Yell; shops by SHOP n's tables, the temple through Darkness's.
- **Sound**: Champions' / Secret's driver (START segment 0x70D0), its
  numbers 2-12; MUSIC (MUSIC.DAX, songs 1-7: the title, the story
  scenes) rendered by the scan and played since 2026-11-14 (5b).
- **Journal**: the SNEG Companion's 65 text entries parse; the GOG PDF's
  table still to make (needs the PDF's bytes from the Project).
- **Checks**: sweep `behave deathknights` (creation, training, knights;
  oracle scratch `dkk_oracle.py`); budget fights SAVE=B RUNAT=815B 134.4 KB
  and RUNAT=98CF (25 monsters) 140.6 KB of 150.

## 7. The journal (Tom, 2026-10-06)

The games tell the player to "read journal entry N" from the printed
Adventurer's Journal. The GOG releases include the journals as PDFs.

What the GOG Curse journal PDFs are (checked 2026-10-06 / 07):
- There are **two different Curse journal PDFs**, both scans of the printed
  journal as two-page spreads:
  - the copy **in the game's install folder** ("Adventurers Journal.pdf",
    6.8 MB, 150 dpi, SHA-256 7c918ead661b...) - every GOG player has this one;
  - a 300 dpi copy (12 MB, Acrobat "Paper Capture" OCR, SHA-256
    d4712a050919...), which Tom attached first - probably GOG's separate
    extras download.
  Only the install-folder copy is supported (Tom, 2026-10-07: stick to the
  one in the Project files); another edition needs its own table.
- All nine journals in Tom's Project (four PRS games + Krynn, Savage
  Frontier) are 150 dpi scans except Treasures (lower).
- The text layers are OCR and unusable for the calligraphic entry font
  ("6razecl {i!(g, fire"); the Curse install copy has none at all.
- Several entries are **pictures and maps** (Entry 4 is a sewer map, 8 a
  drawing, 9 a symbol), which text would lose anyway.
- Entries run in columns and continue into the next column or page.

So the journal is shown as **pictures of the entries**, not text, cut out
of the player's own PDF with a table of rectangles for that exact PDF
(coordinates only). The repo, the firmware and the flasher site never
contain journal text or images; tests use made-up pictures. Each game's
journal gets its own table once its GOG PDF has been looked at.
v0.85.0: **Pool of Radiance's** GOG journal (the copy in the game folder,
6,325,424 bytes, 21 spreads 1328 x 1003 at 150 dpi): its headings are
italic text, not Curse's blue boxes, so `make_table.py poolrad` finds
"Journal Entry N:" and the tavern page's "Tale N:" with tesseract (on the
player's PDF, in scratch space); 58 entries and 23 tavern tales, each
checked by eye (entry 37 is the atlas across a whole spread; the "legend
for all maps" box belongs to none). Pool's scripts also say "TALK ENTRY 55
IN YOUR JOURNAL" (the number first): the mention finder knows that too.
2026-10-31 (Tom: references that don't say "journal entry"
didn't open): the City Council's 18 **proclamations** (PDF pages 8-9,
"Proclamation <Roman>" headings) are kind 'P' in the table, numbered by
the numeral's value - the City Hall's "IN YOUR JOURNAL YOU NOTE
PROCLAMATION(S) ..." opens them; Pool's other wordings now found too:
JOURNAL a few words before ENTRY ("... JOURNAL CALLING IT ENTRY 10"), lists
("UNDER ENTRIES 23 AND 14") and "(ENTRY 33)" lines. Several named at
once are shown one after the other (Back shows the next). Champions'
"TAVERN TALE NUMBER n" too. A Rescan remakes JOURNAL.DAT with them.
2026-10-23 (branch journal-tables): **Secret** (72 entries), **Darkness**
(99; the book has no entry 13) and **Gateway** (62) GOG journals -
`make_table.py secret / darkness / gateway` (tesseract finds the
"Journal Entry N" headings; maps across columns and the picture-and-quote
boxes between Gateway's columns set by hand), every entry checked by eye.
Secret prints the number as a text of its own (play::heard joins them);
Darkness's JOURNAL n op says "...journal entry N." and waits for a key -
the entry is offered there too. 2026-10-24 (branch treasures-finish):
**Treasures** (84 entries, 112 pieces) - its GOG PDF is book spreads, a
72 dpi grayscale JPEG a book page (several pictures a PDF page: the
reader orders them by the content stream's placement, `pdf::page_pictures`;
a table piece has a sixth number, the picture's index; the book view
shows the big pictures as pages). Its one-component JPEGs say 2x2
sampling - TJpgDec now takes such a scan as 8x8 blocks (T.81 A.2.2; the
other journals' pictures unchanged byte for byte). `make_table.py
treasures`; every entry checked by eye. Its scripts say "... AS JOURNAL
ENTRY #N." / "... AS ENTRY #N." (both found). Its start's "you record his
words as the introduction to your journal" (Tom, 2026-10-24) is entry
J 0: the book's Introduction (PDF page 1's right page, page 2's left - 5
pieces, its opening full width), listed as "Introduction"; a card scanned
before needs Rescan for it (the entry count changed).
2026-10-24 (branch champions-finish): **Champions of Krynn** (88 entries,
57 tavern tales, 157 pieces; 8,017,944 bytes, /ID d589480a...). Its PDF
(OmniPage, PDF 1.6) keeps its cross-reference table in a stream and its
pages in object streams: `engine/pdf.*` reads both now (FlateDecode, PNG
row predictors; an object in a stream is inflated up to its own bytes
only, a 32 KB window while it's read). `make_table.py champions`: its
headings ("Journal Entry N", "Tavern Tale N") are a light gold and sit
close under the text before them, so a heading's boundary is the first
blank row above it (`snap_heads`); the maps across a page's columns (13,
23, 45, 72) and the pictures over a column's top set by hand; every entry
checked by eye. Its scripts say "... JOURNAL ENTRY " / "YOU HEAR TAVERN
TALE " with the number printed after (found as Secret's). No introduction
is mentioned by the game (the book's letter from Mothus has no entry).

v0.10.0 did this in a browser page (pdf.js) on the player's PC; Tom
(2026-10-09) wants no PC step: since v0.12.0 the board does it.

How it works (v0.12.0, Curse):
- The card scan finds a .pdf with "journal" in its name in the game's
  folder, reads its cross-reference table and page tree (`engine/pdf.*`,
  classic xref tables or xref streams) and recognises the edition by file size + the
  trailer's /ID (`journal::find_table`). Curse install-folder PDF: 6779800
  bytes, /ID 36ce730a4edce39469cb5215e05df63d.
- `engine/journal_tables.cpp` (made by `tools/journal/make_table.py`, which
  also keeps `tools/journal/tables.json`) lists each entry's pieces: PDF
  page, x, y, w, h in pixels of the page's picture (150 dpi). Curse:
  entries 1-59 (1 on PDF page 2; 2-59 on pages 6-13; 59 comes before 58),
  Tavern Tales 1-62; 138 pieces. Checked by eye against the rendered
  entries (renders stay in scratch).
- Each page is one baseline JPEG (4:2:0, 16 x 16 MCUs); `engine/jpeg.*`
  wraps ChaN's TJpgDec (`third_party/`), decoding only the MCUs the pieces
  need and stopping below the last one. Pixels are stored as one of 256
  colours (a 6 x 6 x 6 cube + 40 greys); paper and show-through (lum > 185,
  not blue; blue: lum > 225) become white.
- `_CYD/<folder>/JOURNAL.DAT` (format in `engine/journal.h`, "GBJ2" written
  last; Curse ~15 MB) keeps every piece at the scan's resolution; a later
  scan keeps a file made from the same PDF. The scan log lists a PDF it
  doesn't know with its size and /ID, so a table can be added.
- The engine watches the printed text for "JOURNAL ENTRY n" / "JOURNAL AS
  ENTRY n" / "TAVERN TALE n" (numbers may come in the next PRINT; every
  wording: `journal::find_mentions`) and, when
  the game next waits for a key, the screen stays to be read (Tom,
  2026-10-10, v0.50.0: it used to jump straight to the entry); the player's
  next tap (or key) shows the entry instead of going on, and after Back to
  Game the game still waits for its tap. The entry: scaled (bilinear) to the
  screen's width, on white, header "Journal Entry 31  1/2", Prev Page /
  Back to Game / Next Page. Without JOURNAL.DAT: "Read Journal Entry 31 in
  your Adventurer's Journal." (as the original).
- v0.13.0: **Zoom** on the entry screen (Prev Page | Zoom | Back to Game |
  Next Page) shows the scan's own size (the maps); wider than the screen,
  a tap on the left / right third moves the view (no dragging). **The book
  view** (`ui/pdfview.*`), the fallback for an unknown edition or an
  unprepared journal: "Open Journal PDF" on the entry screen pages through
  the PDF - whole pages (decoded at 1/2-1/8 with TJpgDec's scaling, fitted),
  Zoom or a tap on a spot = the scan's size there, taps on the edges move
  it; only the MCUs in view are decoded, stopping below the view.
- v0.16.0: the Menu key's Journal tab lists the entries received so far
  (section 4); its Journal PDF tab is the book view.
- v0.23.0 (Tom): both screens' keys are Back | Zoom | Prev Page | Next
  Page. Zoom cycles three levels, the key naming the one shown: entries
  Width (the start) -> Full Size (the scan's pixels) -> Whole (the entry
  fits the screen); the book Whole Page (the start) -> Page Width -> Full
  Size; the middle of the view stays in view. Dragging the picture moves
  it (applied when the stylus lifts - redrawing a scan as it moves is too
  slow); taps on the edges still move it. The book draws each decoded
  block straight to the panel (a few panel rows gathered when scaled
  down) - the old 23 KB decode band didn't fit beside the Play Test, which
  made Zoom say "This page has no scanned picture." Errors now say what
  went wrong (no picture / not readable / not enough memory, with the
  numbers). v0.52.0 (Tom: "no scanned picture" again, opened from the
  Game menu): the Play Test had grown, the two ~8 KB blocks reading a
  page's objects weren't there, and that failure was still reported as
  "no picture" (now it says not enough memory). While the book is open
  the game screen's canvas (64,000 bytes) waits on the card
  (`/GOLDBOX/_CYD/CANVAS.TMP`, `frame::park` / `unpark`) and comes back
  when the book closes; the journal PDFs of all four games read on the
  PC page by page (17 / 21 / 33 / 33 pages, all with a picture).
- v0.64.0 (Tom): no title bar; one slim key row, Back | Zoom | Prev |
  page numbers | Next. v0.66.1 (Tom): the page numbers are just "2 of 3"
  (the entry's number is in its picture; no "Page").
- v0.70.0 (Tom, 2026-10-10: the Steam / SNEG releases): their journal PDFs
  are typeset (InDesign, cross-reference and object streams, thousands of
  objects) - far too heavy to take apart on the board, and nothing the
  page-picture tables can use. But the SNEG folders carry the **Gold Box
  Companion** (`<folder>/GBC/Games/<nn. Game>/`), whose `Game.dat` holds
  every journal entry as plain text (`<journal N>` ... `</journal>`), and
  `JE_NNN.jpg` the entries that are maps or pictures (their text is just
  "(map)" or similar). So when the scan finds a GBC folder with Game.dat,
  JOURNAL.DAT is made from those instead of the PDF (id `gbc:<Game.dat
  size>`): a **text piece** per entry (format version 2: width 0, height =
  the text's length; lines joined into paragraphs, blank lines between
  them), or the entry's JPEG decoded whole when it's a picture entry.
  Text is laid out by the viewer at the screen's width, black on white;
  Zoom cycles Small / Medium / Large text. Curse's GBC: 59 entries, 9 of
  them pictures. The SNEG game files themselves are the GOG ones byte for
  byte (Curse checked), so they share the GOG profile. The book view (the
  Journal PDF tab) can't show a typeset PDF; on a GBC game it says so.
  Only Curse's Game.dat has been looked at; the other games' are assumed
  to be the same format (the scan says when one isn't).
  v0.71.2 (SNEG Pool of Radiance looked at: same format, 58 entries, 12
  pictures): some entries are text, the picture's note ("(picture)"),
  then more text - those become up to 3 pieces (text, the JPEG, text) and
  the viewer shows text and pictures in one scroll (text at the font Zoom
  picks: Whole small, Width medium, Full Size large). The journal's id
  became `gbc2:<size>`, so a Rescan Card rebuilds it.
  Art (Tom asked, 2026-10-11): neither release has Pool of Radiance's own
  1988 cover - the SNEG `game.ico` is the same picture as GOG's
  `goggame-*.ico` (the later Ruins of Myth Drannor art), `gog.ico` /
  `Support.ico` are GOG's generic ones, GBC.exe has only a 32 px app icon,
  and the Companion folder holds only parts, fonts, the map and the
  journal pictures. The game's own title screen (TITLE.DAX: the SSI / AD&D
  page and the "Pool of Radiance" title page) is the only 1988 art there.

- 2026-10-24 (Tom, after using the journal on the boards: "the zoom
  settings ... are not useful"): **columns, Turn, sharper scans**.
  Entries: each piece at its own width (a heading paragraph across the
  page, then the column's pieces - Treasures' Introduction), a little
  white between; Zoom = **Column** (each piece across the screen; the
  start) / **Whole** (each piece all on the screen); Full Size is gone.
  Map entries (marked by eye in the tables, `EntryDef::flags` kMap,
  `make_table.py maps <name> 4,20,...`; the Companion's picture entries
  too) get **Turn**: a quarter turn left (the map's top along the left
  edge), its long side along the screen's - Back | Zoom | Turn | Prev |
  page | Next. Prev / Next go a screenful, stopping where a piece starts.
  Scaling (`engine/resample.*`): Catmull-Rom when enlarging, the area
  each shown pixel covers when shrinking, at most 4x. The Treasures map
  was "horrible" because its scan is a 72 dpi grey JPEG (168 px a
  column) **and** because JOURNAL.DAT turned everything lighter than 185
  into paper - its light grey shading became specks; paper is now from
  232 up (`index_of`; JOURNAL.DAT revision 1: older files are remade by
  the next Rescan) and grey print is stretched to black on the screen
  (`black_point` / `level_rgb`, from 32 of the piece's rows; coloured
  pictures untouched). The journal's words are never replaced by our
  own text (they'd be the journal's content in the firmware). Treasures'
  J1 (the Dwarven Stronghold) is still too coarse to read, so its entry
  is `kClean` (Tom, 2026-11-29, v0.235.0): the scan makes it 3x bigger
  (`journal::clean_map`: Catmull-Rom, 90 and under black, 215 and over
  paper, the shaded rooms one flat grey where a 5 x 5 has neither print
  nor paper) - from the player's own PDF, as every entry; JOURNAL.DAT
  revision 2 (older ones remade by the next Rescan). The Companion's
  JE_001.jpg still stands for it when it is there. The key's smallest
  words stay as the scan has them (a 72 dpi scan can't give more). When the
  Gold Box Companion copied to `/GOLDBOX/GBC` has `Games/<nn. Title>/
  JE_NNN.jpg` for a map entry (the Steam / SNEG Companion's Games
  folders; GOG's Companion has none), the scan makes that entry from the
  picture (`journal::make(..., maps)`; the scan log says how many).
  The book: a **column** at a time (the start), found on the board - the
  page decoded small, cut into 16 strips; a gutter is clear in at least
  half the strips that have print near it (a picture or heading across
  it in a few doesn't close it), narrow runs join their neighbours
  (`journal::clear_strips` / `find_columns`; all seven GOG journals'
  220 pages checked: spreads 4 columns, Treasures' pages 2, maps and
  tables across a page 1); the column's width across the screen,
  scrolling down it; Next / Prev a screenful, then the next column, then
  the next page; the label "3 of 48" over "Col 2 of 4"; Zoom = Column /
  Whole (a tap on the whole page shows the column there); taps on the
  column's left / right quarter go to the column before / after.

- 2026-10-31 (Tom, on his 5.0" S3 with SNEG Pool of Radiance: a tavern
  tale said "an edition the engine doesn't know", and the book view
  refused the typeset PDF): **the typeset journals' text, read on the
  board**. Game.dat has only the `<journal N>` entries - no tavern
  tales, no proclamations (Pool: 23 tales, 18 proclamations; Curse SNEG:
  62 tavern tales), no Introduction - so those mentions found nothing.
  The scan now reads the player's own SNEG PDF's text (`engine/pdf_text.*`:
  each page's content streams in order, fonts' /ToUnicode CMaps, else
  /Differences glyph names, else WinAnsi; composite Identity-H fonts with
  /W widths; q / Q keep the text state; dingbat / ornament fonts - the
  check boxes - dropped; ASCII out: quotes, dashes, ligatures, accents
  folded). `pdf::open_large` takes the tagged books' 2,000 - 11,400
  objects (a table of (size - 1024) x 4 bytes, ~41 KB for Darkness, only
  while the scan reads). `journal::make_book` (engine/journal_book.cpp),
  two passes a page (the page's text sizes, then its lines): **BOOK.TXT**
  (`_CYD/<folder>/`, "GBB1": the pages' paragraphs) and the **sections**
  - a line at a paragraph's start reading "Journal Entry N", "Tale N:",
  "Tavern Tale N", "Proclamation <numeral>", "Introduction", then the
  lines of the page's body size that go on from it (same column below -
  under a picture too -, the next column's / page's top when it stopped
  at its column's bottom or short of it), other sizes (titles, captions)
  passed over, ended by the next heading or text that doesn't go on.
  No table: nothing from the journal in the firmware. JOURNAL.DAT (id
  `gbc4:<Game.dat size>:<PDF size>`) = Game.dat's entries plus the PDF's
  sections Game.dat lacks, as text pieces (`make_gbc`'s ExtraText; SECT.TMP
  while it's made). A typeset PDF without the Companion (no table for it):
  JOURNAL.DAT from its sections alone (`text1:<size>`). Checked against
  pdftotext on the four SNEG PDFs here: every tale and proclamation word
  for word (Pool 23 + 18, Curse 62); the PDF's entries match Game.dat's
  except where a map / picture splits them (Game.dat's are kept). A
  JOURNAL.DAT made by v0.161 or before (`gbc3`) is made again at the
  next start ("Preparing Journals" - no Rescan needed). Untested here:
  the Savage Frontier and Krynn SNEG PDFs (not in this session's files).
  v0.221.3 (Tom, 2026-11-26: Treasures' Introduction read "th e pa rt}'1"): **a standard font named without
  /Widths** (the Steam Treasures journal's OCR text layer is Times-Roman, unembedded) takes Adobe's widths for
  it (`engine/pdf_std14.h` - Times, Helvetica / Arial, Courier 600; any other name as Times), else every letter
  was 0 wide and each piece the OCR placed by itself read as a word; **a gap between pieces is a word space
  past a fifth of the smaller of the two letters' sizes** (the Steam Champions / Death Knights layers' small
  "of" set close before "the": "ofthe"). Checked against pdftotext on all nine SNEG PDFs: only Treasures,
  Champions, Death Knights and the Dark Queen change.
  v0.221.6 (Tom, 2026-11-26: "Correct the Steam journal scanning errors ... That's important!"): **the Steam
  journals' text corrected** (`engine/journal_fixes.cpp`, applied by `make_gbc` to every entry it writes): the
  Gold Box Companion's Game.dat was typed - its typists' slips ("My names is Jarbarkas", "beleive",
  "Zhentarium"), its apostrophes often a space ("I ll", "didn t", "intruder s"); the sections taken from the PDFs
  are the scans' OCR ("~i INTRODUCTION ~", "part}'1", "Uorkh" for Llorkh, a tavern tale's ornament read as "0 ",
  " ." for "."). 188 fixes for an entry each, found by setting each made journal beside the PDF's text and a
  second OCR of its pages (tesseract) and checked by eye; the printed journal's own spellings are kept. Three
  rules for these nine journals only: a lone s / t / d / m / ll / ve / re after a word joined with an apostrophe
  (not Gateway: its ciphered notes), a tale's ornament before "Tavern Tale" dropped, a space before a stop
  dropped. A journal is known by its Game.dat (an FNV-1a of its first 4 KB): another copy is left as it is.
  Not mended: the Dark Queen's Introduction (the General's letter is printed over a picture; its OCR text is
  two broken lines).
  v0.221.9 (Tom, 2026-11-26: "use a picture/image of the letter/page, handling it just like we handle the GOG
  journals"): **the Dark Queen's Introduction is its page's picture** - `fix_picture` names a section shown as
  part of a PDF page's picture (the Dark Queen's 'I' 1: page 3, the spread's left page, 796 x 1066 from 40, 170 -
  the heading "A Letter from the General", the parchment and the seal); `make_gbc` closes the sections' text
  file, opens the PDF in its slot (`ExtraText::open_pdf`), decodes the page's JPEG keeping that part
  (`write_part`) and writes it as the entry's one picture piece. When the page's picture can't be had, the
  entry's text as before. Journal ids "gbc7" (the board), the port's "gbc8": made again.
  v0.265.1 (Tom, 2026-12-05): **GOG's Dark Queen journal has a picture table** (`make_table.py queen`, every
  entry checked by eye; tables.json, journal_sigs k9) - it was its PDF's OCR text: the maps 12 / 25 / 64 their
  headings alone, 52 / 68 OCR slips. 67 entries (the book has no entry 13 - Game.dat's is empty), the maps marked,
  the Introduction the General's letter (as Steam's). Steam Treasures' entry 42 gets its heading "THE GUARD'S
  NOTE" (a journal_fixes line; Game.dat has none, the PDF's is garbled). kRevision 4: journals made again.
  **The book view for a typeset PDF**: BOOK.TXT a PDF page at a time in
  the text-entry viewer (Zoom = Small / Medium / Large text; Prev / Next
  a screenful, then the page before / after; the label "3 of 21" - the
  PDF's pages, each a spread of two book pages), not page pictures: the
  pages are vector text and art (rasterising them needs a font renderer
  and far more memory), and text reads better on these screens anyway.
  Its pictures and maps aren't in it (the maps are the Companion's
  JE_NNN.jpg entries). Messages (Tom: never "unknown edition" for a
  known one): a reference the prepared journal lacks says "Tavern Tale
  9 isn't in this edition's journal (...)"; no JOURNAL.DAT says the scan
  hasn't prepared it (tap Rescan; its log says why).
  **The game's look for text** (Tom, 2026-10-31: "display the text on a
  black background using the game font (the same one chosen in the
  settings) ... the screen included the game border"): an entry that is
  all text (journal entries, tavern tales, proclamations, the
  Introduction) and the book's text pages are drawn in the game's own
  text screen - the frame the game puts round a full-screen text (its
  party menu's: Curse's / Gateway's tables, Pool's boxes, Secret's bars,
  Darkness's BORDERS pieces, Treasures' BORD pieces, the Krynn frames,
  the Dark Queen's marble with the version screen's tall box), black
  inside, the text white in the Game Font chosen in Settings (Original:
  the game's capitals; Clear with lower case; Clear Caps; Darkness's) in
  8 x 8 cells from cell (1, 1), wrapped at spaces (a word longer than a
  line is cut), a blank line between paragraphs. Zoom = **Normal** (38 x
  22 characters) / **Large** (each glyph 2x: 19 x 11), kept for the
  session; Prev / Next a page of lines ("2 of 3"; the last page may end
  early), then the book's page before / after; a drag moves by lines.
  It is drawn INTO the game canvas: `frame::save` writes the game screen
  to `_CYD/SCREEN.TMP` (the canvas stays allocated), `play::text_screen`
  / `text_line` draw, `frame::restore` reads the screen back when the
  viewer closes - no memory beyond the viewer's own (its line table:
  1,000 lines). Shown 1:1 on 320x240 and 1.5x on 480x320 (canvas rows
  0-191 = 288 panel rows; the slim key row 28 px there). Picture entries
  and mixed text / picture entries keep the paper look; the engine's old
  text look is only the fallback (no game open, the canvas parked, the
  card won't take SCREEN.TMP). No Settings switch: it is the look Tom
  asked for, nothing of the original games is changed by it.
- 2026-11-17 (Tom, PoolRad's journal on the board: Column "zooms in very
  very close and you can't see or read anything"; "you didn't include the
  page width view"): the book's Zoom is **Column** (the start) -> **Page
  Width** -> **Whole**. Columns: a run of the page under a third as wide as
  its widest joins its nearer neighbour (`journal::join_margins` - PoolRad's
  first page, one column between two scanned margin borders, is one
  column: the same as its page). Page Width: a scan wider than tall is two
  facing book pages, each across the screen (the key between Prev / Next
  says Left / Right); else the page itself. Changing the zoom keeps the
  spot in the middle (`View::mid_x / mid_y`). The PortMaster port's own
  viewer of every PDF the games came with is the port's (Tom).

## 8. Copy protection (Tom, 2026-10-06)

Skipped. The player supplies their own game files, so the journal word
checks / code wheel questions are never asked; when the game's code reaches
one, the engine carries on as if it was answered correctly.

## 9. Other Gold Box games (later)

Same engine family, same bring-your-own-game rules: the Krynn games
(Champions, Death Knights, Dark Queen), the Savage Frontier games (Gateway,
Treasures) and Forgotten Realms Unlimited Adventures (FRUA - playing its
user-made designs). The engine keeps everything game-specific behind a
per-game profile from the start, so they can be added to this repo after the
four Pool of Radiance series games. Not started.

Recognised on the card from v0.3.0 (folder names Tom uses: CHAMPIONS, DEATH,
QUEEN, GATEWAY, TREASURE, UNLIMIT, or the full titles; also KRYNN, SAVAGE,
FRUA): the DAX games open in the viewer like the main four; Dark Queen and
Unlimited Adventures are listed as "newer format" (their .TLB / .GLB files,
looked for up to two folders down; since 2026-10-24 Dark Queen's open in
the Resource Test - below).

First look at Tom's GOG files with `dax_inspect` (2026-10-07):

| Game | Containers | Pictures |
|---|---|---|
| Champions of Krynn | DAX, all blocks read | EGA pictures + animations, all parse (523) |
| Death Knights of Krynn | DAX, all blocks read | EGA pictures + animations, all parse (415) |
| Treasures of the Savage Frontier | DAX, all blocks read | VGA pictures like Darkness (460) |
| Dark Queen of Krynn | **"HLIB" containers** (`.TLB` / `.GLB`, files split over DISK1-3 folders), plus GAME.FON | not looked at yet - a newer engine generation |
| Gateway to the Savage Frontier | DAX, all blocks read | EGA pictures parse (238); only 1 animation - its PIC files differ, to check |
| Unlimited Adventures (FRUA) | "HLIB" `.TLB` / `.GLB` like Dark Queen, plus PCX / LBM pictures | not looked at yet |

**The Dark Queen of Krynn** (2026-10-24, phase 1 - foundations; facts and
the plan in the Project's claude/queen_facts.md): a new program (DQK.EXE,
C, RTLink overlays inside the EXE, not EXEPACK) over HLIB libraries; its
scripts are Darkness's ECL (ECL.GLB, every block decodes with
kDarknessEcl), maps GEO.GLB (any size, 4 bytes a square), monsters
MONCHA.GLB, records a C struct (Unlimited Adventures' layout).
`engine/hlib.*` reads the libraries (directory, ids, nested pictures,
`EntryReader` with RleReader's calls for data entries) and decodes the
pictures a row at a time; the Resource Test lists DISK1-3's files and shows
their pictures and data. **16 colours on the classic boards**: every VGA
picture carries an EGA colour per palette entry, and the EGA install's
pictures are exactly the VGA ones through that table (checked pixel for
pixel) - so the engine reads the player's VGA files as GOG installs them and
draws them in 16 colours itself, no EGA install and nothing made by the
scan; 256 colours on the PSRAM boards. The scan finds the folder holding
DISK1-3 (`data_dir`; a library saved before needs Rescan).
Phase 2 (2026-10-24, the Project's claude/queen_facts_2.md): DQK.EXE is
read as it is (`exepack` Info::plain; its C data segment at file 0x63A20,
its words C strings - `text::kCString`); maps of any size (`geo::Map` w / h,
`load_hlib`, no wrapping); the screen from FRAME / GEN.TLB's parts at the
places their headers give, the 3D view from the wall sets' slots and BACK,
the area map from TOPVIEW (`engine/hlpic.*`, `engine/qview.*`); its text
GAME.FON's rows 0 2 3 5 7 8 9 10 (`font::load_fon`); its characters (a
414-byte C struct, `party::from_queen`) and SAVGAMx.QSV saves
(`savegame::read_queen`); the Play Test (Dev Tools only) runs ECL.GLB 4
from the party menu (`src/game/play_queen.inc`).
Phase 5 (2026-10-30, queen_facts_5.md): the overland of Taladas (ECL.GLB
5; game bytes 0x24 = 1 and not 3D - `play::q_overland`): its script holds
the 38 x 30 map's terrain and moves the party itself (0x111 / 0x112, the
picture's 0x25 / 0x26, BIGPIC 240 / 241 in 0x3E); the engine draws the
picture in a sunk box with the marker (ALWAYS.TLB part 29), steps with
0x23 = the direction and the program's own move when the script leaves
0x03 under 255; the icon picker (CBODY's 49 icons); Modify without the
items' figures.
Rules read 2026-11-08 (v0.178.0): who may learn / memorize a spell (ovl
0xA 0x5A311, by levels: cleric spells and the gods' specials - Wisdom over
8 and a cleric, a knight past 5th or a paladin past 8th; druid spells a
ranger past 7th; magic-user spells Intelligence over 8 and a magic-user
or a ranger past 8th); caster levels (res 0xB4E0: none of cleric,
magic-user, ranger past 7th, knight past 8th - 6; else max(cleric,
knight), ranger - 7, max(magic-user + the robe's moon, ranger - 8), the
items' 12); training's new spell from the robe's list (mode 5,
0x5AFD9); its fight words through its boxed print (res 0xCD31: a word
whose space is just past column 38 goes without it and the row ends).
v0.179.0: its moons are its game block's bytes 0x1FA-0x1FC (phases),
stepped once a day by the clock (0x5D6E: counters 0x1FD-0x1FF, at 8 / 1 /
6 the phase on, 3 -> 0; a new game's all 2); a mage with a robe: the
moon new -1 / full +1 to its saves (0x8576) and caster level (full past
5th, 0xB5E6), 1 / 2 extra spells to memorize counted over levels 1-9
(0x4501C). In a fight a human magic-user with armour readied (ranger to
8th) can't use magic-user spells (0x5A402) - Secret's, Darkness's,
Treasures' and Death Knights' can-learn the same. Darkness's and
Treasures' computer uses no items (their item routine is empty).
Round 8 (2026-11-09): Death Knights' and the Dark Queen's computer uses
no items either (Death Knights' 0xA4D3 walks them but never keeps one;
the Dark Queen's DQK.EXE 0x2E105 is empty), and in those four games the
computer's spell begun earlier goes off after its morale test (one fleeing
says so first) and its items - their turn routine sends a computer
fighter straight to its AI (Death Knights GAME.OVR 0x9384 -> 0xA21B +0x141;
the Dark Queen 0x2DF74). The Dark Queen's Turn Undead (DQK.EXE 0x25E77,
menu 0x22DC7, computer 0x2E078, finder 0x260BE): plain levels (its
0xBE14), max(cleric, paladin - 2), Majere's (record word 0x19B = 2) + 2,
9-13 -> 9, 14+ -> 10, less game byte 0x0F; Darkness's walk of the table;
its computer turns when not fleeing (`turn_rule` 4). Its fight pages:
after a hit (0x25020: the attacker 10, "Attacks" 11, the target 12, the
words from 13) or a damage text (res 0x8F04) a fall goes on at the row
after the words' last - "goes down" / "and is Dying" / "is killed" after
a hit, "Goes Down" / "Goes Down and is Dying" / "is killed" after a damage
text; a box with words left past row 21 waits for a key (res 0xCEEA,
"Press button or enter to continue" - `FSt::More`), is cleared and goes
on at its top; the weapon's name ends with a space (res 0x9FDC). The
moon's extra spells: a magic-user spell of any level, slots or none
(0x45519). Champions: its computer turns only with an undead of type 1-4
in sight (its finder's limit is a stack leftover, the AI's last dice's
side count: 4 - 2 after a d8 of 8, not kept); its can-learn has the
armoured human magic-user's fight clause too (GAME.OVR 0x2DD6B: a ranger
past 8th, or a passed dual class with a former ranger past 8th and a
magic-user level, may). Training's new spell: Champions (GAME.OVR
0x25666) after a magic-user's new level or any training of a ranger past
8th; Death Knights (0x199DE) as the Dark Queen - a ranger's own new level
past 8th (`play::train_offers_spell`).
Treasures' own items (GAME.OVR 0x2E15B, 2026-11-08): byte 0x3E 0x11 puts
effect 0x3D on the user (already there: "is already affected", nothing
used; the Potion of Spell Enhancing's 0x9F lasts 1d4 x 10 + 40, "Is
empowered", its caster 3 levels higher - 0x40DEF); 0x10 shows GEO block
0x3D's walls (columns 10-25, rows 2-17, the item's name on row 21;
nothing used); 0x0F (the boots' jump) works in fights only. In fights
(v0.179.0): the jump (0x2DBF3) aims as spell 0x7F's row (Dimension Door:
an area of radius 0, range 4); a square someone stands on - "cannot go
there"; else effect 0x9C goes ("is free to move" when it was on), the
user moves there, "jumps"; aimed or not (the aim left: nothing said) a
charge goes and the turn is over. The original looks only at who stands
on the square - a wall too; with Game Fixes only a square the jumper can
stand on (Dimension Door's). A map in a fight is shown as outside one,
the items screen back after its key, nothing used, the turn not over.

**Area bursts** (v0.202.0, Tom 2026-11-15: watched in DOSBox, then built
as its routine - the Project's claude/queen_explode_facts.md): Stinking
Cloud, Cloudkill, Fireball, Delayed Blast Fireball, the Necklace, Ice Storm
(and Lightning Bolt under water) burst where they land - the view on the
square aimed at, rings 1 .. 3 x area + 1 of the spell's COMSPR picture (2k -
1 a ring, at random angles, a third of a square further out each ring),
the field back after. 40 ms a ring (the original waits nothing; its own
dice there, ours separate so play never depends on them).

**An area's order and aim** (v0.267.0, Tom 2026-12-05): everyone an area
spell or burst takes is taken in a spiral (`combat::in_area`,
`spiral_key`): the centre square first, then each ring outward, a ring
clockwise from its north square (N, NE, E, SE, S, SW, W, NW, then the next
ring from its N) - each one's save, damage, burst, fall and skull on its
own pages before the next. A fighter of several squares counts from its
square earliest in that order. The aim is on a square (`aim_square`):
Manual - the cursor's square, also one of a big monster's (a troll's lower
square in reach, its head not: the spell goes there; the box stays on that
square); Next / Prev - the target's square nearest the caster, in sight
first; an area spell centres on that square (before: always the monster's
first square, out of reach or not).

**Curse's travel map: the places named** (v0.268.0, Tom 2026-12-05: "it
doesn't tell you which dot or square on the map is what"): `play::map_labels`
gives each mark's name and centre while BIGPIC 0x79 is up and the party's
square would show (the profile's `wild`; not after picture 0x50). The marks
are the program's place numbers 0 - 13 (columns / rows DS 0x6D5A / 0x6D7A;
14 - 31 are points on the roads, no mark): Tilverton, Shadowdale,
Ashabenford, Dagger Falls, Standing Stones, Voonlar, Phlan, Teshwave,
Essembra, Hap, Yulash, Hillsfar, Zhentil Keep, Myth Drannor - the names from
the travel scripts (ECL1 blocks 80 and 81, "YOU ARE AT THE EDGE OF <place>":
each block names the places it reaches and fills its other numbers with a
neighbour's name; across the two each number has one real place). The
front ends draw them (the CYD's screen: not drawn). Shown whenever the map itself is on screen and no picture lies over it
(`pic_over_map`, v0.271.2) - never the party's square's rule (after picture 0x50 - a small town's - the original
keeps its square hidden until another picture; the names had taken that rule and so were missing after a town and
on the northern map, whose script shows 0x50 first - Tom, 2026-12-06). The party's square
blinks as the original's does (coab's MapCursor: drawn, then the picture
put back, over and over while a menu waits).

## 10. Engine UI rules (carried over from CYD-Classic-Games)

- Big targets, stylus taps (Tom uses a DS Lite stylus, firm presses). A tap acts
  on release, at the point where the stylus came down. No drags or swipes,
  except scrolling the logs and the brightness slider (Tom, 2026-10-09) -
  and those work by taps too.
- Errors stay on screen until tapped (Tom, 2026-10-09). The games' own
  timed messages keep the games' timing.
- Tap highlight (Tom, 2026-10-09; v0.24.0): resistive screens are finicky
  and the engine can be slow to answer, so what a tap acts on lights up
  before anything else happens: an engine key gets a bright ring (cream
  edge, gold inside); on the game screen a menu line word, a list line or
  a party menu line has its letters drawn in the highlight colour (15). A
  key or word already lit blinks off (70 ms) and on. Afterwards it is put
  back as it was unless the screen was redrawn there. Since v0.104.0 (Tom,
  2026-10-17) it lights up as the stylus TOUCHES (ui::poll_press), not
  as it lifts; the tap still acts on the lift, at the press point; a press
  that ends without a tap (a drag) puts it back.
- No "are you sure" confirmations. Title Case on keys and headings.
- Layout always from the panel size, never fixed for one board.
- Colours of the engine's own screens from `src/ui/style.h` (dark: black, navy
  keys, cream text, gold accents).

## 11. Other platforms (Tom asked, 2026-10-07)

The engine is written so it can be moved off the CYD later (a Raspberry Pi,
a PC, PortMaster handhelds):

- `src/engine/` is plain C++17 with no Arduino, display or touch code (CI
  builds and tests it on Linux). Files come in through `dax::ByteSource`
  (any file API), pictures go out as one 320x200 canvas of palette indexes.
- **The platform layer** (Tom, 2026-10-12, v0.91.1: "you have to be coding
  with a hardware abstraction layer"): `src/platform/*.h` is all the game
  code may ask of the machine - `platform.h` (milliseconds, the log, the
  heap figures), `file.h` (the card's files: `plat::File`, `plat::open /
  exists / remove / mkdir / card_ready`, `plat::FileSource`), `audio.h`
  (sound out: a filler of 8-bit samples) and `memlog.h` (the memory log).
  Implementations: `src/hal/platform_esp32.cpp`, `hal/audio.cpp`,
  `hal/memlog.cpp` (the boards: Arduino, the SD library, heap_caps, the
  DAC / I2S) and `tools/host/` (a PC: stdio files under a folder that
  stands for /GOLDBOX, the test driver's clock, stdout - the playsim and
  the sweeps run on it).
- **The game code** `src/game/` (play: the party menu, exploring, camp,
  shops, fights - `play.cpp`, `play_fight.inc`; the Screen / Walk Tests:
  `look.cpp`, `walk.cpp`) uses only the engine and the platform layer: no
  Arduino, board, display or touch headers. It draws into the canvas and
  takes keys / taps through its own API (`game/play.h`). CI compiles it
  with nothing but `-Isrc` and runs `tools/host_tests/test_platform.cpp`.
- **The CYD front end** - `src/ui/` (screens, keys, touch, the canvas on
  the panel: LovyanGFX), `src/app/` (the library scan, settings),
  `src/boards/`, `src/hal/` - is what a port replaces.
- Rule from here on: game logic takes **key events** like the original
  (letters, arrows / keypad, Enter, Esc); taps on menu words, list lines and
  combat squares are turned into those keys by the CYD front end. A gamepad
  (PortMaster) or keyboard maps onto the same keys.
- A port = the platform layer (`tools/host` is a working example for a
  PC) + a front end: show the canvas (e.g. an SDL2 texture, scaled), turn
  input into the game's keys / taps (`game/play.h`), the engine's own
  screens (settings, journal, library). Still CYD-only (TODO): those
  engine screens are drawn with LovyanGFX in `ui/viewer.cpp`.
  Tom (2026-10-07): PortMaster versions are a **stretch goal** - keep the
  engine easy to port; an SDL2 front end is held in reserve (a PC test build
  isn't wanted for its own sake).
- **Engine comforts** (things the originals didn't do, added for the small
  CYD screens) each have a switch in `src/app/features.h`, so a fork for
  bigger screens can drop them with a build flag (Tom, 2026-10-10):
  - `CYD_BIG_ICON_PREVIEW` (v0.59.0): the icon editor's big preview of the
    new combat icon - 480x320 always, in the Enhanced Map/Party Display strip; 320x240 with
    Settings -> Large Icon, in the editor's empty right side;
    a tap flips ready / action.
  - `CYD_DEMO_TAP_STOPS` (v0.64.0, Tom): a tap or key stops the title's
    Demo (the title comes back); the original's demo can't be stopped.
  - `CYD_CLEAR_FONT` (v0.73.0, Tom: the Gold Box Companion offers other
    fonts; easier reading matters on these screens): the engine's own
    **Clear** font - upright, bold (2-pixel stems) capitals, digits and
    punctuation, plus real lower case - in place of the game's narrow
    slanted capitals (glyphs 1-26 and 32-63; lower case gets glyphs of its
    own, so the program's mixed-case words - menus, character sheets -
    print as written; the scripts' text is stored in capitals and stays
    so). The game's symbols and frame pieces (glyphs 0, 27-31, 64-176) are
    kept. Drawn for the engine, glyph by glyph, in
    `tools/fonts/clear8.txt` (`tools/fonts/make_font.py` makes
    `engine/font_clear.cpp`); the Companion's Font_01-03.bmp were only
    looked at (they are the game's own font, lightly retouched, capitals
    only). v0.73.1 (Tom): OFF unless the player picks it (settings.h
    `clear_font`; the other comforts are on by default), and switching it
    mid-game (Game menu -> Options) changes the text already on the screen
    too: every 8 x 8 cell holding exactly an old-font text glyph (one
    colour on black, or black on one colour for the menu's choice) is
    redrawn in the new font, then the 3D view, the party list and the menu
    line are drawn again (`font::set_clear` with a canvas).
    v0.74.0 (Tom): a third choice, the player's own **Pools of Darkness**
    font (block 201 of 8X8D0.DAX in their Pools of Darkness folder on the
    card; its glyphs 1-26 and 32-63, capitals only) - the key is **Game
    Font**, cycling Original / Clear / Darkness (Darkness only offered
    when that folder was found; settings.h `game_font` 0 / 1 / 2, older
    files' Clear = 1). `font::set_letters` swaps any of the three, mid-game
    too (the same redraw; checked pixel for pixel against a fresh start).
    v0.84.0 (Tom): a fourth, **Clear Caps** - the Clear font's capitals,
    digits and punctuation without its lower case, all capitals as the
    games print (`font::kClearCapsLetters`, settings.h `game_font` 3);
    the key cycles Original / Clear / Clear Caps / Darkness.
  - `CYD_ICON_PORTRAIT` (v0.84.0, Tom: the games have no character
    portraits, but View Character leaves room for one): the character's
    combat icon at three times its size (72 x 72) in an 88 x 88 box where
    Pool draws its portraits - Curse: cols 27-37, rows 2-12, framed with
    the 3D view's own frame tiles (`layout::picture_frame`); Pool: its own
    box, top right. Where the game has a portrait (Pool: every character,
    NPCs too) the portrait comes first and a tap on it swaps to the icon;
    a tap on the icon flips ready / action (with a portrait: action ->
    the portrait again). An NPC from the monsters' files shows its CPIC
    picture, as in fights. Off: as the originals (Pool's portrait from the
    party menu only). Settings key **Icon Portrait**.
  - `CYD_ITEM_FIXES` (v0.90.0, Tom: "an optional fix, making the Flame
    Tongue match the AD&D description"): items the originals got wrong,
    made as AD&D describes them. Pool's Flame Tongue (type 36, name word
    "Flame Tongue", +2, 0x3D 0x16, no code) becomes a Long Sword +1 Flame
    Tongue - Curse's record: +1 (its "+1" name word), effect 0x06 with
    code 0x80 - so +2 against regenerating creatures (type 10, trolls), +3
    against cold-using / avian ones (types 9 / 12), +4 against undead
    (type 4), its blows fire (the AD&D 1e sword's figures). Made as
    characters are read (`play::character_read`), items are taken
    (`rules::add_item`) and the switch turns mid-game; the files keep the
    original's bytes (`write_character_files` writes a copy put back, its
    effect gone). Settings key **Game Fixes** (on by default; As Original
    turns it off).
  - `CYD_ICON_GALLERY` (v0.71.0, Tom: making icons a value at a time is
    "one of the worst parts of the game"): the icon editor (Alter -> Icon,
    Create New Character) opens on a gallery - pages Icons (32 ready-made
    icons), Heads (all 14), Weapons (all 32 bodies) and Colors (24
    schemes), each cell the character's icon with that choice in place.
    v0.71.1 (Tom, on a 2.8": too small to pick from): the icons are shown
    at twice their size, 4 x 3 to a page, with big Prev / Next boxes and
    "1 of 3" to their right (Up / Down step on past a page's end too). A tap (or Up / Down) puts it on the character at once (the
    480x320 big preview follows; on 320x240 the gallery fills the screen,
    so its big preview waits for the editor). Edit opens the original
    editor for fine work, whose Exit comes back to the gallery; Done (or
    Esc) asks the original's "Is this icon ok?" over the old / new pairs,
    No back to the gallery. The pictures are the player's CHEAD / CBODY
    parts at the character's size; the schemes and combinations are the
    engine's own numbers (`engine/icon_looks.*`, host-tested). The SNEG
    Gold Box Companion has no ready-made character icons (its Head.bmp /
    Body.bmp are the same parts; its other pictures are the NPCs), so
    there was nothing of the player's to take them from.
    v0.74.0 (Tom): the GOG release of the Companion does have combat icons
    (GBC/DAX-Icons-EGA: 24 x 24 BMPs in pairs, odd = ready, even =
    action, dark grey behind). With the player's copy of the Companion's
    GBC folder on the card as **/GOLDBOX/GBC**, its pairs follow the
    ready-made icons as more gallery pages ("Gold Box Companion Icons").
    v0.271.3 (Tom, 2026-12-07): when /GOLDBOX/GBC has none, the game's own
    `<game folder>/GBC/DAX-Icons-EGA` is used (Steam's games each carry a GBC
    folder; `play.cpp gbc_icon_dir`), and Clean Up Game Files keeps those
    BMPs (its rule removed a game's GBC pictures).
    The games' character records hold only head / body / colours, so a
    pick is the engine's own note, by name, in `_CYD/<folder>/ICONS.TXT`
    ("NAME=n"); fights draw the picked pair instead of the head / body
    icon (dark grey see-through, black kept black). Tapping another gallery
    icon or Edit drops the pick. Never shipped: the Companion is its
    author's work, read only from the card (Tom, `engine/gbc_icons.*`,
    host-tested with synthetic BMPs).
  - `CYD_COMBAT_ROLLS` (Tom, 2026-10-31: "room below the display of hits
    and misses to show the rolls ... It will also help in troubleshooting
    combat issues"): every game's fight shows, under each message at the
    panel's foot (rows 19-21, cols 23-38 - below the message's own lines,
    never over them: with too few rows the Needed lines go first), the
    rolls that message tells of - "To Hit: 17+2=19" and "Needed: 14" (the
    d20, the modifiers counted from THAC0 20 - 20 - THAC0 plus the fight's
    own: Bless, range, backstab, the weapon against that creature ... -
    and 20 - the target's AC as it stood against the blow), "Damage:
    4+3=7" when it hit (the dice, then everything else up to the points
    done); a miss page the last d20 missed; each hit of several its own
    page's. An attack of several blows (darts' 3, a fighter's 2) pages
    EVERY blow in turn while the rolls show - a miss "Misses" with its
    d20, each shot flying (Tom, 2026-11-06: only one dart seemed thrown;
    the originals page the hits alone, a miss only when nothing hit). Spells, breath, monster touches: the target's save ("Save:
    12+1=13", "Needed: 14", "immune") and the damage as rolled, before
    the target's defences and save (the message says what was taken); a
    touch spell's d20. Light grey (the Dark Queen: cyan - its words are
    grey). The engine writes the rolls down only while a fight runs with
    the switch on (`combat::g_rolls`; nothing reads them back - fights are
    the same roll for roll either way; 656 bytes while a fight runs).
    Settings key **Show Rolls** (on by default; As Original turns it off).
  - `CYD_AREA_PREVIEW` (Tom, 2026-12-06: "the squares affected ... highlighted a
    different color as the target square is moved around so the caster can line up
    their spell"): while a caster aims a spell with a shape - an area round a square
    (Fireball, Ice Storm, Sleep ...), a cloud (Stinking Cloud's 2 x 2 with the aimed
    square its top-left, Cloudkill's 3 x 3, Blade Barrier), a cone (Cone of Cold,
    Fear, Defoliate) or a bolt (Lightning Bolt, its bounces) - the squares it would
    take are dotted yellow with the shape's edge round them (`combat::shape_squares`,
    the cast's own geometry; play_fight.inc `aim_preview`); nothing from a wall.
    **Sleep** also frames each creature in its area (Tom OK'd from a mock-up): green
    asleep whatever 4d4 rolls, yellow on some rolls, red never - the cast's own spending
    of the dice in the area's order (`combat::sleep_chances`; resistances not shown).
    Settings key **Spell Areas** (on by default; As Original turns it off).
    `tools/devkit/aim_shots.sh` snapshots an aim (scratch only).
  - `CYD_CLOUD_NEAR` **Cloud Placement** (Tom, 2026-12-06: "the target square shouldn't
    always be the NW square ... it should be the closest square to the caster"), an
    Enhancement (`rules::kEnhCloudNear`), on by default: a 2 x 2 cloud (Stinking Cloud,
    Darkness's Blade Barrier) has the aimed square as its square nearest the caster and
    spreads away from them (`combat::cloud_corner`: the caster east of the square - the
    cloud goes west; south - north; level - east / south as the originals). The originals
    always lay it east and south of the aimed square. The computer's casters the same.
    Off: the originals'.
  - `CYD_POOL_CLASSES` **Paladins & Rangers** (Tom, 2026-12-06: "add the Paladin and Ranger
    classes to Pool of Radiance ... an Enhancement ... a toggle ... off by default"), an
    Enhancement (`rules::kEnhPoolClasses`, not in `kEnhAll`), **OFF by default**, off under
    Original Games. PoolRad's program has the two classes' names, to-hit rows, saves, hit
    dice (a ranger's 2d8), ages and money dice, but offers neither and has no experience
    for them. On: Create New Character offers a human Paladin and Ranger (Curse's order:
    Cleric, Fighter, Magic-User, Thief, Paladin, Ranger) and a half-elf the Ranger (after
    its Thief; its age the half-elf fighter's - the program has none) and the Cleric/Ranger
    (after its Cleric/Fighter, Curse's place - v0.271.1, Tom: "You forgot the Cleric/Ranger
    class combo for Half-Elves"; the program has its name and row; good alignments; each
    class trains on its own table, so the ranger's training mask is the fighter's alone -
    the program's would train it with the cleric). What the tables lack
    is put into the loaded copy (`classes::Tables::pool_extra`), as Curse has it and the
    Player's Handbook gives it (pp.22-25): least abilities (paladin Str 12 Int 9 Wis 13
    Con 9 Cha 17; ranger Str 13 Int 13 Wis 14 Con 14), the ranger's three good alignments,
    experience for levels 2-8 (Paladins Table I, Rangers Table I) and none past 8th (its
    fighter's last level), the paladin's saves 2 better than the fighter's, the ranger's
    class bit the paladin's (Curse's - no PoolRad item names the ranger's own bit). Rules:
    the fighter's Constitution bonus for both, a 1st-level ranger's two dice each with it;
    3 attacks in 2 rounds from a paladin's 7th and a ranger's 8th; a new paladin has
    Protection from Evil for good (its effect 0x08), Heal (2 hit points a level, once a
    day) and Cure (a disease a week per five levels) on View - the words the engine's own,
    the day / week kept as effects 0x8C / 0x8D (Curse's numbers; PoolRad's last is 0x8B),
    the cures used counted in the week's effect (PoolRad's record has no place for
    Curse's 0x191); Turn Undead from 3rd level as a cleric two levels lower
    (`combat::pool_paladins`); a ranger's level in damage in melee against the giant class
    (`combat::pool_giant_class`: PoolRad's monsters have no class bits, so by name - the
    program's own foe names, a first word KOBOLD GOBLIN HOBGOBLIN ORC GNOLL BUGBEAR OGRE
    TROLL ETTIN, or a last word GIANT; no effect in the record). The party's rules as
    Curse's (a paladin and evil never together, three rangers at most), in the engine's
    words. A paladin or ranger brought into Curse by the engine's Add Character gets
    Curse's own paladin / ranger effects there. **Turned on, the key says** that such
    saves will likely not work in the original game and the characters might not import
    into Curse outside the engine. Not done (Curse doesn't either): detect evil, immunity
    to disease, the ranger's surprise and tracking. Checks: `behave pool` ONLY=palrang
    (177), host `test_pool_classes`.
  - `CYD_COMPANION_VIEWS` (Tom, 2026-11-01): the Enhanced Map/Party Display panel's views
    (section 4). 480x320: a tap on the panel cycles **Map -> Party ->
    Battle** (Battle only in a fight); a fight starts on Battle and the
    player's own view (Map / Party, the last picked) comes back as it
    ends. Party: a row a member (26 px, 2 px apart - fewer with 8) -
    the combat icon (the fight's own pictures; outside a fight made from
    the record, ready pose only, then let go), the name (gold: the
    selected / the turn's), "HP now/most", a bar (green, yellow under
    half, red under a quarter), then (Tom, 2026-11-10) the classes left
    and the state right. Classes: "Fighter 7" / "Cleric 6/Ranger 6" when
    they fit beside the state's whole words, else "F7" / "C6/R6" (C D F P
    R M T, K the knight; M = Magic-User or Mage); as View shows them (a
    dual-classed human's former class once the new one passed it, grey;
    the classes white, "/" grey; a class with the experience for its
    next level - name and level, "M1" too - yellow, Tom, 2026-11-14:
    `create::ready_classes`, the training hall's own test - the game's
    level / race limits; Gateway by its party list's routine; worked out
    only when experience, levels, race, stats or the Ext change, never in
    a fight, the rule tables read for the moment). State: OK unless something is wrong,
    else the health word, then Drained (Tom, 2026-11-10: levels lost to a
    drain and not restored - `create::drained`: the record's lost levels,
    0xE7 - 1 to 127 only: 0x80 on is a monster record's filler, PoolRad's
    NPCs' 0xFF - or a class below its best level in Darkness / Death Knights /
    the Dark Queen; a saved game's drained characters too; never OK beside
    it), then the effects worst first (Asleep,
    Paralyzed, Held, Stunned, Fleeing, Charmed, Afraid, Poisoned,
    Diseased, Blind, Cursed, Slowed, Blessed, Hasted, Invisible,
    Protected - from the game's own effect numbers, profile fight.facts);
    whole words while they fit, then the longest shortened first (Unc,
    Par, Prot, Pois, Dis, Invis, Anim, Sleep, Stun, Flee, Charm, Fear,
    Curse, Slow, Bless, Haste, Stone, Drain - no full stops, Tom), then "+" for
    more. Colours: Dead / Dying / Drained red; Fled / Away / Gone
    grey; OK, Blessed, Invisible, Hasted, Protected green; the rest
    yellow. Battle: the field is 50 x
    25 squares in every game (`combat::kW / kH`); the part it uses (ground
    or fighters) fitted as large as fits, square cells (panel: 159 x 200,
    at most 8 px - the full field 3 px = 150 x 75; turned on its side it
    would be 3 px too, so it keeps the game's way round; 320x240's page:
    at most 12 px, the full field 6 px = 300 x 150). Grey walls / barriers
    (move cost 0xFF), mid grey crossable obstacles, dark open ground; dots
    green the party and allies, red the other side (team byte - charmed
    ones switch), dark green a dead member's body, blinking (400 ms) the
    asleep / paralysed / held / stunned / fleeing and fallen members; the
    turn's fighter ringed white, what Aim points at gold, the game
    screen's 7 x 7 window outlined blue; under it the turn's name and HP,
    the aim's - the whole display at the area's foot (Tom, 2026-11-10),
    the legend on its last line - "Party" green,
    "Foes" red, "Blink: no turn" (Tom, 2026-11-10: no round / "x v y"
    line, no colour words). Map view (every board, Tom 2026-11-10): no
    area / script / map lines (the Walk Test keeps them), one legend line
    "Red: Locked  S: Secret". Redrawn when what it shows changes (checked
    every 150 ms), straight to the display - no memory kept; the
    playsim's COMPANION=1 writes each view beside its snapshots.
    320x240 (and the 5.0" board's 2x view; Tom, 2026-11-01): in a fight
    the **Map** key shows the Battle view over the game screen until a
    tap; the fight's own key row (manual Move / Aim) gets a Map key before
    Game for it (its arrows 2 px narrower). Settings key **Companion
    Views** (on by default; As Original turns it off: the map alone).
    v0.266.0 (Tom, 2026-12-05 - the battle map with hit points, as the Gold Box Companion's): `play::PanelDot` gives
    each fighter's **footprint** (`w` x `h` from `combat::squares`: a troll 1 x 2 - it had been cut to 1 / 2 a side)
    and `ally` (the party's side, not in the party); **a foe none of the party can see is left out** (`combat::hidden`
    for every party member standing - invisible, blinked away); `PanelField::tw / th` (the aimed-at footprint);
    `play::panel_card` - what the game's fight panel tells of a fighter (name, hit points, AC, the readied weapon, the
    status word) and its effects, for the Android app's card. The boards' Battle view draws the footprints. The
    hit-point boxes, zoom and camera are the PortMaster front end's (its SPEC). v0.266.1 (Tom: "Check the rules on
    the spell"): a foe hidden from a plain look (`combat::hidden(b, -1, t)`: invisible, blinked away) is shown when a
    party member standing sees it - Detect Invisibility puts effect 0x18 (`mon.detect`) on its caster (seen cast in
    camp: PoolRad, Curse, Secret, Darkness, Champions - 5 rounds a level, AD&D's) - but not when that one is asleep,
    held, paralysed, stunned or blind. AD&D's range (1" a level) and 1" path aren't kept by the games' own rule
    either (`hidden` has none). Blink stays hidden (a teleport, not invisibility). v0.266.2: **Faerie Fire's outline
    shows an invisible foe** on the map (AD&D: "outlining can render otherwise invisible creatures visible"; Pools of
    Darkness's own words "outlines otherwise invisible creatures") - not one blinked away; the fight's rules still
    count it unseen (-4 to hit it, the originals'). Invisibility to Animals hides only from animals - the party sees
    it. Checked by the sweep's `visible` mode (a foe given each effect, a party member Detect Invisibility, held,
    blinded, panel_dot asked): Curse, PoolRad, Secret, Darkness, Treasures - every case as above.
  - `CYD_CAMP_FIX` (Tom, 2026-11-01: "add the Fix menu option to the
    PoolRad encamp menu (and any other game that lacks it)"): of the nine
    games only Pool of Radiance's camp lacks Fix (checked: the camp words
    each program holds). With the switch Pool's camp is "Save View Magic
    Rest Alter Fix Exit" and its Fix is Curse's code (`fix_party`,
    `spells::fix_plan`) with Pool's own cure spells (kPoolCamp), rest,
    memorizing and wandering monsters (an encounter breaks it off as a
    Rest's). Settings key **Camp Fix** (on by default). Whether such
    additions get their own "Game Enhancements" list beside Game Fixes is
    Tom's open question (docs/TODO.md).
  - `CYD_CHEATS` (Tom, 2026-11-01): the in-game Game menu's **Cheats** tab
    (last), keys **Healer**, **Merchant**, **Sanctuary** - usable only
    while the party stands at the exploring menu (3D, wilderness or an
    overland map; dimmed with a note otherwise: not in a fight, a camp, a
    shop or while the game asks). Also (Tom, 2026-11-16) at a place that
    is a script's menu alone - Curse's travel menu and its menu-only
    towns (no 3D map, the script waiting on its menu line;
    `cheat_menu_place`): leaving the cheat shows that menu again, the
    script still waiting there. Each opens the game's own screen with
    the exploring screen waiting on the card (`_CYD/CHEAT.TMP`); leaving
    it puts that screen back and the exploring menu, no script involved.
    Healer: the game's temple (its own list and words; Darkness's Repair
    too), every cure free - no price asked, nothing paid. Healer and
    Merchant (Tom, 2026-11-01: "so the user knows they're in a store")
    show the picture the game's own temples / shops show in place of the
    3D view - the last PICTURE (and the head word with it: Pool's / Curse's
    shopkeepers are a head and a body) before a script's temple / shop
    opens (`ecl::ShopFinds` shop_pic / temple_pic; SHOP n in the list
    games), a person or event picture before a big one, a shop at the
    goods' own prices first, never the game's camp / treasure picture;
    drawn from its script's file (`pic_file_override`), read once a game;
    the exploring screen, its picture state and VGA colours come back on
    leaving. Checked in the playsim: Pool, Curse, Secret, Darkness,
    Gateway, Treasures, Champions, Death Knights, Dark Queen. Merchant: the
    game's shop with the goods of all its shops (Curse-style games: the
    ITEM blocks every script's shop sets out - `ecl::find_shops`, SAVE 1
    into the shop word with a TREASURE before the COMBAT; Darkness,
    Treasures, Death Knights, Dark Queen: every SHOP n list of the
    program); its Sell's "Deal?" starts on Yes (Tom, 2026-11-28 - the
    games' own shops keep their originals' word), each kind once, on the heap while open (Curse 72, Pool 88,
    Darkness 144, Treasures 167 goods); Buy / View (Sell, Id) / Appraise
    as the game's shops; the goods' own prices - factor 16, the games'
    ordinary shops' (Tom, 2026-11-01: not Curse's / Death Knights'
    half-price merchant's); Id free (no price taken; the game's question
    from its "I'll identify your ..." without the price before it);
    selling is the games' one rule (half value); the coin exchange Game
    Fix as in any shop. Sanctuary: the game's camp opened without the area's
    before-camp script, its rests (and Fix) never interrupted - no
    wandering monsters, no city watch, no camp-interrupted script -
    Darkness's towns allow Rest and Fix there. **Trainer** (Tom,
    2026-11-06): the game's own training hall - its party menu as a hall's
    PROGRAM 0 opens it (Train, Human Change / Knight Change where the game
    has them, View, Modify ...) - with every class trained (the hall word
    0x7EA8 = 0xFF while it is open; the word as the game had it on leaving
    and in a save made there) and free (`train_free`: no gold check or
    payment, Gateway's "who pays" skipped - the games' training has no
    other cost); otherwise the game's training (`train_character`: one
    level a visit, the experience held, race limits, the new spell, the
    hit points, its messages). Modify Character works there on anyone at
    any time (the game's `can_modify` experience check skipped), within
    the game's own Modify bounds (stats by race / class, hit points by
    level - the originals' formulas, made for new characters: a trained
    character's hit points can be above the upper bound, and touching the
    hit points or Constitution pulls them into it; Exit puts all back),
    Keep recalculates as the game does; the item being changed is
    marked in its colour as in the game's own Modify (Tom, 2026-11-06:
    unmarked it was unusable - v0.173.1). Begin Adventuring goes back to the
    exploring menu as it was; a Load (the Dark Queen's menu has it) ends
    the cheat. Checked in the playsim (TRAINTEST=n, MODTEST, MAXHP;
    TRAINFORCE=1 opens it where the save's start stops): Pool, Curse,
    Secret, Darkness, Gateway, Treasures, Champions, Death Knights, Dark
    Queen - every member trained, no gold taken, Modify opened and left
    unchanged. Settings key **Cheats Tab**
    (on by default; off hides the tab). Where: play.cpp (cheat_*),
    viewer.cpp (the tab), engine/ecl.* (find_shops).
  - `CYD_CHAR_EDITOR` (Tom, 2026-11-29): the **Character Editor**, the Cheats page's key (in a
    game, where the other cheats open; "Save your game first" on the key and the page). A
    member's stats, hit points, experience, levels, coins, age, condition and name; their items
    (Ready, Remove, Id, Uncurse, the count), any item of the game added (the catalogue
    `_CYD/<folder>/ITEMCAT.BIN`, made by the card scan from the player's own item files -
    play::prepare_game; a card scanned before v0.245.0 gets it at the next start), the effects the game
    names taken off, spells learnt into the book. Limits: the game's own (Modify's bounds, the
    last level, the experience its tables ask) by default, or No Limits (Tom, 2026-11-30: stats
    3-25, levels to the game's last, experience 2,000,000,000, age ten years under the race's greatest, hit points 225,
    coins 60,000 - a buffer under each storage for what the game adds). No race or class changes. Undo All: the party as the page found it. The engine:
    play.h `edit_*`, play_edit.inc; other front ends: docs/character_editor.md. Check:
    tools/devkit/edit_all.sh (every game's edited save B loads in the original - DOSBox).
  - `CYD_NO_RACE_LIMITS` (Tom, 2026-11-21): **Disable Race Level Limits**, a cheat the
    player opts into (off by default; the Cheats page's "No Race Limits" key): no race
    stops a class's levels (training, and Restoration's own lower limits since v0.264.4);
    the games' own last levels stay.
    A race's limit holds AT OR PAST its level (the originals test "level == limit", where
    nobody is past it): a character the cheat took past its limit stays stopped with the cheat
    off again - and so does an over-limit character from an edited save, which the originals
    would train on (ours; the behave checks expect it).
  - `CYD_AUTO_IDENTIFY` (Tom, 2026-11-30, one of the Gold Box Companion's):
    **Auto-Identify**, a cheat, off by default and under Original Games: an
    item taken from a treasure, bought, given or traded comes into the
    member's inventory identified (record 0x35's low 3 bits cleared, as the
    games' own Id - `rules::add_item`), and an unknown copy of a carried
    known pile joins it (`rules::pile_onto`). Items already carried stay
    as they are. Check: `behave features` K10.
  - `CYD_WEAK_ENEMIES` (Tom, 2026-11-30, one of the Gold Box Companion's):
    **Weak Enemies**, a cheat, off by default and under Original Games:
    every foe of a fight at its start, and any that joins it (summoned),
    at 1 hit point of 1 (records 0x1A4 / 0x78 - play_fight.inc
    `weaken_foe`), so morale reads as unhurt; experience (rolled hit points
    x factor + base) and treasure as the game gives them; breath that does
    the breather's hit points does 1. The party's side is left alone.
    Check: `behave features` K11.
  - `CYD_STACKED_AC` (Tom, 2026-11-30): **Stacked AC Bonuses**, a cheat, off
    by default and under Original Games: every armour class bonus adds up -
    a ring of protection's plus counts over magic armour (the originals drop
    it there, as DMG p.130), so do Darkness's / Treasures' / the Dark Queen's
    cloaks of protection and Treasures' slot-5 items, and two rings' pluses
    both count (the originals take the better). Armour against bracers stays
    the better of the two. No game has an amulet of protection (every game's
    item list looked through). Gateway's "Ring Of Prot. +2" of type 69 gives
    no armour class in its game's table - with the cheat or without.
    Check: `behave features` K12.
  - `CYD_MAX_HP` (Tom, 2026-11-06): **Max Hit Points**, a cheat the
    player opts into - the Settings key (with its help) and the same
    switch on the Cheats tab (both show and change `Settings::max_hp`; OFF
    by default; As Original turns it off, All On leaves it). On: every
    level gained by training (a hall, the Trainer) takes each hit die at
    its highest (`create::Dice::max`: fighter / paladin d10 -> 10, ranger
    / cleric / druid d8 -> 8, thief d6 -> 6, magic-user / monk d4 -> 4,
    two dice at 1st level as the game rolls them, the Krynn games' and the
    Dark Queen's tables alike) and the rest of the game's sum is unchanged
    - Constitution, the multi-class division, the fixed gains past the
    last hit die. Since 2026-11-06 (Tom: "newly created characters should
    get the max hit points for first level") a new character's too: every
    class's 1st-level dice at their highest (rangers' / monks' / the
    Krynn games' two dice all), and the levels its experience trains to at
    creation, then the game's own creation sum (with Game Fixes a
    multi-class's per-class rule, section 12); only the hit point dice
    (`Dice::hp`, set by create's hit point routines) - the stats and money
    stay rolled. The save files are what the game would write with those rolls.
    Checked by hand in the playsim: Curse paladin Con 17 +13, cleric Con
    16 +10, F/T +7, F/MU +7 / +4; Pool C/F/MU Con 12 (8+10+4)/3 = +7;
    Treasures F/MU/T Con 18 (MU) 4/3 + 2/3 = +1; Champions knight Con 18
    +14.
  - `CYD_READ_TIME` (Tom, 2026-11-10: "messages ... flash past so quickly
    you can't read them. That's not acceptable"): **Readable Messages** (on
    by default, `comforts_off2` bit 16) - a message the originals show for
    their delay and take away (the menu line's notes - "Not Enough
    Experience", a shop's word, "Not enough Money.", "Must be unreadied",
    "X breathes a sigh of relief." - a camp spell's lines, the rest's
    words, a script's pause after its text, PoolRad's treasure Detect
    lines) stays at least 1 s (`play::read_ms`, kReadMs), or until a tap.
    The originals' delay: Speed x 100 ms (PoolRad x 225) - none at speed 0.
    Fights keep the Speed setting (the player's own choice; Tom,
    2026-11-10: a sweep's pace is the Speed option's too). Checked by
    sweep's `flashcheck` (tools/playsim/flash_check.inc, devkit
    flashcheck.sh: text rows wiped under 1 s with no input; READTIME=0 the
    originals' timing).
  - `CYD_AUTO_JOIN` (Tom, 2026-11-16): **Auto Join** (on by default,
    `comforts_off2` bit 32) - an item taken from a treasure joins a pile
    of the same its taker carries (the game's own Join test,
    `rules::same_pile`; Secret's for Secret: arrows with arrows, +1 arrows
    with +1 arrows), so it needs no slot - a full list (16 items) takes
    it then; the weight still stops it (`rules::pile_onto`, take_loot).
    Off: each take a new item, as the originals.
  - `CYD_SAVE_INFO` (Tom, 2026-11-17): **Save Slot Info** (on by default,
    `comforts_off2` bit 64) - Save Which Game's letters: an empty slot's
    dark grey, a used one's white (`text::Menu::dim`; highlighted, an
    empty one black on light grey - Tom, 2026-11-17). While Save / Load
    Which asks (not the Dark Queen's buttons, not Darkness's Load from
    Secret) the game screen inside its border is the highlighted slot's
    save (Tom's choice from the mockups, 2026-11-17): at the left "Slot D",
    its time (`plat::file_time` - a platform with a clock: the handhelds;
    the boards' weak stand-in has none), the place (`engine/places.*`: our
    own table of each game's script blocks to their common names, from
    the blocks' own words and the guides - Tom, 2026-11-17: fine to keep
    in the repo), the square and facing, the game's clock, "8 party
    members"; at the right the party as Enhanced Map/Party Display cards - icon (each
    record's, an NPC's own picture), name, hit points or state, classes,
    a bar - always in the game screen: an Enhanced Map/Party Display panel beside the
    game keeps the party in play and its map (Tom, 2026-12-12; v0.275.3 -
    `play::set_side_panel` does nothing now). Read from SAVGAMx (the position, the
    block and clock words at their places per format, the end's member
    files) and each member's record into a `SavePeek` (~4 KB on the heap
    while the question is up). The list drawn again as the question ends.
  - `CYD_ADD_INFO` (Tom, 2026-11-18): **Character Info** (on by default,
    `comforts_off3` bit 1; an Enhancement) - while Add Character to Party
    lists the characters (every game, every source; not the Dark Queen's
    Delete list) the screen's right half (columns 20-38, a grey divider
    at 19) shows the highlighted one in the game's View Character style:
    the name in cyan, sex and race, alignment, class (over two rows when
    long), the levels; the six scores in green beside the combat icon
    twice its size; AC / hit points / THAC0 with the game's own words,
    the numbers to the right edge; the readied weapon and armour; "from
    saved game A" for a saved game's member; the state when not Okay. A
    saved game's member's line shortens to the name and the slot letter.
    The character is read as Add reads it (`load_guy`, into `AddPeek`,
    ~5 KB on the heap while the list is up), the party untouched.
  - `CYD_QUICK_ACTIONS` (Tom, 2026-11-09): **Quick Actions** - what each
    party member may do when Quick (an NPC: the computer) plays it in a
    fight. The Game menu's **Quick** tab (between Logs and Cheats; with it
    on, Exit Game is a narrow two-line key so seven tabs fit) - an ENGINE
    page like Settings / Cheats (Tom, 2026-11-09: "I intended it for the
    game/settings menu of the engine where you could use smaller fonts and
    be more descriptive ... the whole screen"; v0.185.0's page drawn into
    the game canvas, `_CYD/QUICK.TMP`, is gone): the whole screen under the
    tab bar, both sizes (layout from the panel; the 5.0" sees 320x240). Down
    the left the whole party - every member, its full name, NPCs marked
    "NPC" at the key's right - one lit (the one shown; a tap chooses
    another); on the right that member's eight switches as keys, two
    columns of four, each with a box (ticked: a lit key, the box filled and
    checked) and the column's full name (Melee, Missile, Spells, Items,
    Bandage First, Move, Turn Undead, Guard - "Move", never "Advance";
    two lines when one doesn't fit); under them a strip saying what the
    switch last tapped does, ticked and unticked (`quickacts::kDesc` -
    Spells: the Magic On note; Bandage First: unticked = the game's own
    order), or a line about the member shown (an NPC: the computer's, all
    ticked but Bandage First as it starts); bottom: Back to Game and a
    circled "?" (the whole story; a tap closes it). A tap on a switch
    flips it and writes QUICK.TXT at once (a failed write says so in the
    strip). The keys are engine keys: lit as the stylus touches (the tap
    highlight). No typing / no party: a note instead. The game screen is
    untouched (nothing parked; the game waits while the menu is up).
    Unticked: **Melee** - no blow at a foe next to it (a thrown weapon can
    still be thrown at it, Missile ticked); **Missile** - no shot or throw,
    and no missile weapon readied (the melee one); ticked (v0.196.6, Tom,
    2026-11-11: "If they have missile enabled, and they have a missile
    weapon and ammo, and they are not engaged ... they should use their
    missile attack") one of the player's own Quick characters readies its
    best loaded bow / crossbow / sling whenever no foe is next to it -
    whatever the games' rating says (theirs keeps a +3 sword over a plain
    bow and walks) - and the choice is made again at each step of its
    turn, so the bow comes back out once the foe it fought is gone (the
    originals choose once, at the turn's start); thrown things (darts,
    daggers, oil, holy water) and the NPCs stay by the games' rating.
    **The weapon by its damage** (v0.218.0, Tom, 2026-11-25: "choose the
    weapon that is most likely to do the most damage. Take into account the
    number of attacks ... str bonuses, range, dex bonuses"): with Quick
    Actions on, one of the player's own Quick characters no longer uses the
    games' rating (dice x sides + 8 x plus + 2 x bonus + 2 a missile attack
    past the first + 3 one-handed - no Strength, Dexterity, to-hit or AC):
    each weapon it may use is readied on a copy of it and the game's own
    recalculation gives its to-hit, dice, damage bonus and attacks
    (Strength, Dexterity's missile bonus, pluses, the arrows' plus, the AD&D
    1E thrown rule when on); its expected damage a round = attacks (a
    launcher's / thrown weapon's rate of fire, at most the ammunition left)
    x the chance to hit the foe's AC (a 1 misses, a 20 hits) x the average
    damage (large foes' dice), against the best foe it could use it on now
    (one it can hurt by the game's rating - immunities, pluses needed). Next
    to a foe: the melee weapons and bare hands; else, Missile ticked, the
    missile weapons, those that reach a foe in sight first; nothing to shoot
    (Missile unticked, no ammunition): the melee weapon to go in with. A
    cursed weapon held stays. **Flasks of oil are an item** (Tom,
    2026-11-25): thrown only with Items ticked, Missile or not
    (`combat::quick_weapon`, `think`'s missile_ok; fight_check R13). Bows
    shoot twice a round in every game (their type's 4 half-attacks), darts
    three times; a composite bow takes Strength to hit and damage (its
    type's melee flag 0x04, the games' rule). **Holy water** (v0.219.0,
    Tom): a missile weapon, but only at a foe it hurts - PoolRad's /
    Gateway's undead (effect 0x75: 1d6 + 1); elsewhere its own dice (1d1 -
    1: nothing), so never thrown. **After a Quick fight** (v0.219.0, Tom:
    "ready their melee weapon and shield. This impacts their armor class"):
    a member whose weapon Quick changed and who ends the fight with a missile
    weapon (or nothing) in hand readies again the weapon and shield it held
    before (the same items - type, name words, plus - by the game's readying;
    a cursed one held stays; play_fight.inc `qa_restore`). NPCs and
    monsters keep the games' rating; **Spells** - casts
    nothing; ticked it casts its memorized spells as the games' AI does
    (the same choice as monsters' and NPCs': d7 rounds by priority, its
    targets, the spell out of memory). That is each original's **Magic
    On** (2026-11-09; Tom: "I could have sworn that Quick casted spells"):
    every game's AI spell step casts for one of the player's own only
    while the fight's Magic flag is on - control byte over 0x7F (NPCs,
    monsters) or the flag (Curse GAME.OVR 0xC0C8 [DS 0x75F4], PoolRad
    0xB187 [0x6E30], Secret 0xD58F [0x8E14], Gateway 0xD6FD [0x8901],
    Champions 0xCBBC [0x7198], Darkness 0x9FEA [0xAEDA], Treasures 0xAE2C
    [0xA5CB], Death Knights 0xA830 [0xC4BE], DQK.EXE 0x2E15B [0xB1CB];
    Darkness / Treasures / the Krynn sequels count 0x7F as the computer's
    too); Alt-M in the fight menu or during Quick play toggles it ("Magic
    On" / "Magic Off"), and every fight starts with it off (Curse 0xF3C8
    after "A battle begins..."). Checked in DOSBox: Curse's bar fight and
    PoolRad's goblin guards on Quick - Magic Off, no spell of the party's
    used; the flag on, the magic-users "Casts a Spell", their Magic
    Missiles gone from memory. So Spells starts unticked (the games'
    start) and with the switch off no character of the player's own casts
    on Quick (no Alt-M here);
    **Items** - no potion, wand or other item; **Move** - never steps
    toward enemies (holds its square: guards when it can't reach), and with
    Melee unticked and no missile to use it never steps either; **Turn
    Undead** - never turns; **Guard** - where it would guard the turn just
    ends. **Bandage First** ticked: a dying friend is bandaged at the
    turn's start (before items, Turn, spells, the blow) in every game -
    PoolRad too, whose computer never bandages; unticked: the game's own
    order (below, section 12). Free attacks and guard blows stay the
    game's. Defaults: everything ticked but Bandage First and Spells -
    each game's own Quick exactly (Magic Off) (checked: the fight fuzzer's action logs with the
    defaults and with the switch off identical in all nine games). The
    party's **NPCs** (Tom, 2026-11-09) have switches too: they start at
    everything ticked but Bandage First - Spells TICKED - which is exactly
    the originals' AI for them (their spell step casts for a control byte
    over 0x7F, Magic On or not), so with the defaults nothing changes;
    unticking limits an NPC's AI the same way (our comfort, section 12);
    with the switch off, or charmed onto the other side, an NPC is the
    game's. Monsters (charmed ones too) always the game's AI. Kept
    by NAME in `/GOLDBOX/_CYD/QUICK.TXT` (a comment line "# Quick
    Actions 2: ..." - v0.184.0's "# Quick Actions:" files, whose Spl did
    nothing, are read with Spl unticked and rewritten so -, then a line a
    name: the eight switches as 1 / 0 in the columns' order, a space, the
    name; names compared without case and trailing spaces; an unknown name
    has the defaults of its kind at the time - own or NPC; once its line is
    written the line decides, whatever kind it is later), so the switches follow a character across save
    slots and into the later games; read at each fight's start and when
    the tab opens (a byte a party member kept, `play::qa_mask`), written
    (QUICK.NEW, then renamed) at each change. The Settings key **Quick
    Actions** (with its "?" help; `comforts_off2` bit 8; on by default -
    the defaults are the originals'; As Original turns it off): off,
    Quick is each original's and the tab is hidden. Where:
    `engine/quickacts.*` (the file's lines), `combat::Fighter::qa`,
    `combat::think` / `choose_weapon`, play_fight.inc `ai_step`,
    `game/play_quick.inc` (the masks, the file, the tab's model
    `play::quick_begin / quick_name / quick_npc / quick_get / quick_toggle`),
    viewer.cpp (the tab's drawing and taps, the Settings key).
    Checks: rules4 ONLY=quickacts (NPC cases too) / quickpage (the tab's
    model), fight_check R13 with QAFUZZ=1 (NPCs too; QANPC=1 makes the
    party's last member an NPC), tools/devkit/qa_verify.sh; the tab's
    pictures from the real firmware in QEMU: tools/devkit/qemu_shots.sh.
    **Continue** (v0.217.0; Tom, 2026-11-24, for the Android app's game
    chooser - "Continue (the last save) first", his OK for the engine call):
    `play::newest_save()` - the open game's newest saved game by its file's
    time (`plat::file_stamp`, optional: a weak 0 here; without times the
    last slot there) - and `play::continue_game(slot, c, &why)`: from the
    title sequence or the party menu, Load Which Game's load of that slot,
    then BEGIN Adventuring (Darkness: its own saves, no "Load from where?").
    Checked through the port with the nine GOG releases: eight went into
    their game; Gateway's GOG copy has no saved game ("no save").
    **Snapshot** (v0.226.5; Tom, 2026-11-28, the Android app's Report a Problem - "a save of their current
    game state ... just at that moment and wouldn't take any of their save slots or overwrite anything"):
    `play::snapshot(dir)` - the files a save to slot A writes (the game's format, the vault, the journal's
    list) written into `dir` (its parent must exist) with the save and cache folders pointed there for the
    call; false with no party in play. Checked through the port (PoolRad): the save loads where it was made,
    no file of the game's changed.

## 12. Where the engine differs from the original games (Tom, 2026-10-10: keep this list up to date)

- **v0.280.0** (Tom, 2026-12-16): Fire Shield's zap is resisted by the attacker's magic resistance at the caster's
  level; a new Game Fix **Area Spells Hit Images** - an area spell strikes every mirror image (all gone) and still
  harms the caster.
- **v0.279.0**: a new Game Fix **Resist Confusion/Cloudkill** (Secret, Darkness, Treasures, the Krynn three):
  a creature's own magic resistance stops them as any spell; the originals let both through it.
- **v0.278.0** (Tom, 2026-12-15: magic resistance tested every way): a creature's own magic resistance (the record's
  figure - Secret, Darkness, Treasures, the Krynn three) now also stops damage spells, as each original's damage event
  does (the engine had it against effects only; Treasures' never stops its caster's own spell); the Dark Queen's
  Mirror Image takes blows and keeps its count in the top three bits (its handler); a new Game Fix **Mirror Image's
  Count** (Curse, Champions, Knights - their handlers take one off the caster's level kept beside the count); Script
  Dice also the Queen's (its RANDOM has PoolRad's 0 - 254, its scripts use it).
- **v0.277.0** (each game's program read): Race Adjustments for Curse, Gateway and Secret too (Secret's own never added
  them - the engine had); Magic Resistance signed in Darkness, Treasures and the Queen (their programs'), Mirror Image
  taking blows in Champions and Knights, Haste / Slow right on the sheet in every game but PoolRad / Curse / Gateway
  (their switches); Selling a Stack also Champions', not the Queen's.
- **PoolRad's mistakes from poolrad-decomp (v0.276.0)** - each a Game Fix, on by default, As Original: the
  original's: Race Adjustments (PoolRad's races' own, never added by its program - it tests the race menu's loop
  variable), Magic Resistance (the level's sum a byte: a low caster against 15% always resisted), Mirror Image
  Blows (PoolRad's images take spells only), Giants vs Dwarves, Gnomes (the -4 tests the defender's target's name),
  Training's Experience (cut before the hall's checks and the Yes), Haste / Slow on the Sheet (shown the wrong way
  round), Selling a Stack (every pile a twentieth; single arrows the bundle's price), Random Treasure (the wand's
  d3 + 1, the potion's d11 - blanks -, the javelin's straddling row, a second 48 / 49 the last type), Extra
  Healing's Name, Bracers AC 2 (the data's AC 4), Script Dice (RAND 255 0 - 254), Script Damage Flags (DAMAGE
  without bit 7: the flags byte counted as hits). The engine's twelve places where it never copied the original
  (Dispel Magic every target, the diagonal step's cost, scribing, Appraise, coin room, traded coins' weight, ROB,
  Bash at 19+, Quick with darts, the location line, a magic-user with nothing to learn) have no switch.

- **The Dark Queen's place box in a city (Tom, 2026-11-29)**: the original
  shows only the time there; the engine shows the square and the time as
  every other game does ("x,y N 00:00") - kept.

- **Restoration with no class able to rise (PoolRad, Curse, Gateway;
  v0.214.9)**: when every class is at its race limit or its last level,
  the originals' routine (Curse GAME.OVR 0x31D1D, PoolRad 0x29C5B, Gateway
  0x38C29) still raises the class an uninitialised local names and sets
  the experience to 10,000,000 - undefined (stack leftovers). The engine
  gives back the hit points and counts the lost level off, and raises no
  class.
- **The Darkness-family temples' Restoration and Repair (v0.214.9)**: the
  spell's own routine (`create::dk_restore`), as the originals' temples
  call it; Repair restores until no class can rise (at most 64 times -
  the original's loop end not read).
- **Spell lists, every game (Tom, 2026-11-18; v0.210.9)**: one way in all
  nine - Up / Down move the lit spell a line at a time and the window
  scrolls a line as it passes its edge (the originals: Curse-type lists
  wrap inside the page, the Dark Queen's scroll a line with a scroll bar);
  Next / Prev on the menu line turn a page (no further than the last full
  page) whenever there is more below / above - Prev whenever the window
  isn't at the top (Curse-type originals: only past the first heading;
  the Dark Queen's have no Next / Prev). A turned page lights its first
  spell (the originals keep the line). `sl_scroll_to_sel`, `sl_page`.
- **Modify (every game; v0.210.1)**: no difference now in its steps - the
  stats, 18/xx (the fighter types, the Krynn knight too; 17 -> 18 first)
  and the hit points' one-bound-at-a-time rule are the originals'
  (`create::modify_stat` / `modify_hp`). Kept: the Dark Queen's most bound
  gives its fighters d8 a level below the dice (DQK.EXE ovl 0xB +0x354B).

Everything here is on purpose; anything else that plays differently from
the originals is a bug. Engine comforts with a `features.h` switch are
marked (switch); since v0.72.0 the player can also turn each one off in
the game's Settings (As Original: all of them).

- **PoolRad's loads forget the block's state** (Game Fixes, v0.203.5):
  Begin after a load clears the saved block's own words 0x4C00-0x4C1F
  unless the program was already in that block (0 as it starts: Phlan),
  as entering a new block does - DOSBox. A save's one-time events then
  happen again, and the graveyard (4:10) puts every load at its entrance
  0,4 E. Kept so; with Game Fixes the saved words stay.
- **Paladins' casting level in Darkness and Treasures** (Game Fixes,
  v0.201.0): their caster-level routine (GAME.OVR 0x36C2E / 0x40CC7)
  takes max(level, former level) a class and returns 6 for one with no
  cleric or magic-user level and ranger under 8 - with no test of the
  paladin, so a pure paladin casts at 6; Death Knights' the same shape
  (its knight). Kept so; with Game Fixes a paladin's cleric spells take
  the paladin's level as the earlier games do.
- **A PoolRad character's hit points and a Constitution item (Curse; Game
  Fixes' Imported Hit Points, v0.220.0)**: Curse's import leaves the
  character's hit dice count in record 0xE6 - the field a human's change of
  class uses for "levels before the change" - so when the Girdle of the
  Dwarves or an ioun stone changes Constitution, the original counts no level
  and the maximum hit points drop to the dice rolled (DOSBox, 2026-11-26: a
  dwarf fighter 8 with Constitution 16 and 56 hit points readies the Girdle -
  Constitution 17, 40 hit points; the engine the same with the fix off). With
  the fix a character with no former class has every level counted (64).
- **The Constitution bonus to poison saves (every game but PoolRad; Game
  Fixes' Poison Save Bonus, v0.221.0)**: the originals add the dwarves' and
  halflings' +1 to +5 (and Constitution 19+'s) to the poison NUMBER in the
  record (Curse GAME.OVR 0x3B654-0x3B735), and a save is made when the roll
  and its changes reach that number (0x36382) - so the bonus makes the save
  harder (a dwarf fighter 8 with Constitution 16: 14 where PoolRad has 10).
  With the fix it is taken off the number (6). The books: PHB p. 15 (dwarves),
  p. 17 (halflings); the 19+ part is in none of the three books here
  (unchecked) - the fix only turns the originals' own sum the right way.
- **Death Knights' Remove Curse and Heal** (Game Fixes, v0.201.0): its
  Remove Curse (0x2CD27) and Darkness's in a fight look for effect 0x2B
  while Bestow Curse gives 0x24 - the curse stays; Death Knights' Heal
  cures effect 0x3D, not Feeblemind's 0x44, and none of the other ills
  (Cure Disease, spell 0x27, is an empty routine there - kept). With Game
  Fixes Remove Curse lifts the bestowed curse as well (0x2B still
  first) and Heal ends Feeblemind.
- **Poison's slow damage** (Game Fixes, v0.200.3): in Secret, Darkness and
  Treasures the poison damage effect (0x0F, under Slow Poison), run out,
  renews effect 0x1A - the dwarves' to-hit effect - instead of itself
  (GAME.OVR 0x112AE / 0x1AE7B / 0x2096F): one hit point lost, then none,
  and the poisoned holds 0x1A for 10 minutes. Kept so; with Game Fixes a
  point every 10 minutes, as the other games (rules::poison_clock,
  combat's round end).
- **Secret's Barkskin** (Game Fixes, v0.196.17): the original runs Heal's
  routine for it (hit points, cures, no effect); fixed: no healing, its
  effect 0x0D for 4 + the caster's level rounds. Effect 0x0D itself (in
  Secret, Darkness, Treasures - GAME.OVR 0x11277 / 0x1AE48 / 0x20927, the
  saves' phase; the Dark Queen DQK.EXE 0x4E0AD): + 1 to a save not against magic
  (Death Knights' 0x30, GAME.OVR 0x1CB11: AC 1 better and + 1 to a save
  not against an item's / monster's spell), as the originals (its d20
  - 1 for blows at it is lost there - not followed).
- **Side-steps** (ours, every game; Tom, 2026-11-06): a side-step's step
  script (entry 0, before the move) sees the party facing the way it
  steps - C04D the step's direction, C04E the wall that way - as the
  original's step after a turn would; the party's own facing is back when
  that script is done (unless it moved or turned the party), so the move,
  the view and the arrival script (entry 1) have the party's real facing.
  Until v0.172.0 the step script saw the facing: Pool's step scripts that
  ask "facing the well / a locked door?" (Kuto's Well's kobolds, the city
  hall's "THE DOOR IS LOCKED" late in the day - its step script tests
  the hour 0x4BC9 against 14; seen at 22:00) fired on a side-step away and
  their No / fight held the party back.
- **Game speed** (Tom, 2026-11-06: fights sluggish at speed 0): no
  longer ours - the attack frame's pause before a blow's messages is the
  originals' 100 ms always again (v0.268.1, Tom 2026-12-05: the swing seen
  before every blow; 10 ms + 10 a speed step from 2026-11-06), and **a fight
  page's sound is heard out before the next page** (hit, miss, burst, the
  fall's death sound - 3 s at most; `heard_sound`, `sfx_busy`): Tom,
  2026-12-05, a sweep / several blows / an area spell at speed 0 - "each one
  completes before the next is even rolled"; the originals on a period PC
  (DOSBox's own cycles) took that long drawing, the engine draws at once, so
  the next sound cut each off and the kobolds went "all at once". A
  sweep's "sweeps" page now comes before the first blow's swing (the
  original in DOSBox). Otherwise speed 0 waits nothing, as the originals' Turbo Pascal
  Delay(speed x 100 ms; Pool x 225) (until v0.170.1 the engine waited 0
  as 4). A game starts at its program's own speed - 4, Pool 1 (each
  program's start-up / per-run reset; `start_speed`) - and a saved game
  brings its own (the game block's speed byte, as the originals load it).
  The fight's fixed waits are the originals' (Quick 200 ms, an attack's
  frame 100 ms, a burst 70 ms a frame, the skull 10, a flight's steps);
  a monster's steps wait nothing (150 ms each before). A script's text
  prints speed x 3 ms a letter (Pool x 10; 12 ms at every speed before;
  Treasures prints a page at once - its letter routine, GAME.EXE 0x6870,
  has no wait, DOSBox; Gateway's letter wait not found - taken as x 3;
  the Dark Queen's read: x 3, its game delay x 100 - DQK.EXE's own
  Delay(ms) counts its 72.8 Hz clock). A rest's messages ("has memorized",
  "Healed", "interrupted") stay the game delay, as the originals' rest
  routine (PoolRad GAME.OVR 0x2A332: speed x 225 ms; Curse 0x2B693 /
  0x2B74B: x 100; v0.196.2 - was ours, speed x 0.3 s), Readable
  Messages' 1 s at least. The Dark Queen has a second delay (DQK.EXE
  0xD380, v0.240.0): table[speed] from its program (10, 100, 250, 500,
  1,000 ... ms) - its "Healed" / "interrupted", and in fights "Casts a
  Spell", the damage-from lines and the waiting 0xB14E lines ("lost a
  spell" ...); its melee results the game delay x 2 as the others.
- **Charm and lost levels in PoolRad** (Game Fixes, Tom 2026-11-11,
  Valhingen's vampire): PoolRad's fight end (no list of effects it takes
  away) keeps a charm's effect after the fight - with Game Fixes it ends
  with the fight (and one in a loaded save goes), as the later games' lists
  and AD&D. Its NPCs come from monster records with 0xFF in the lost levels
  / their hit points (0x74 / 0x75 - MON1CHA / MON3CHA's Dirten): the
  original counts 255 levels lost (Restoration and training count it down,
  a hit point each; a drain wraps it) - with Game Fixes a byte of 0x80 or
  more is none (`rules::lost_levels`). Checked: fightfuzz FUZZCHARM=1 R16
  (no charm after a fight; R16NEG=1 - the fixes off - fires in PoolRad),
  host test test_drained.
- **A tap in a fight** (Tom, 2026-11-10): never skips a page, a picture or
  a skull (until v0.195.0 a tap moved the pages on and cut pictures short -
  the engine's own, from v0.32); the fight's pace is the Speed setting's.
  A tap on the fight while the pages show or the computer plays takes
  every party character off Quick (NPCs, the animated and the fleeing stay
  the computer's) - the originals' Space key; one taken off mid-turn gets
  its menu once its pages are done. Checked: fightfuzz FUZZTAPQ=n
  (fight_check R14: no page moved, no one left on Quick, no computer
  action for one taken off; nine games).
- **Pool's elven runes** (Tom, 2026-11-06): the parchment on Sokal Keep's
  elf (ECL op 0x3C, PROTECTION: a word in runes - font glyphs, each
  cell's byte + 1, in white in the cleared left box from row 5, as the
  original draws them) shows under each rune word its letters - the
  original leaves them to the code wheel. The letters are the word of the
  script's own that fits the runes (the words it SAVEs to compare a typed
  answer with, read from the player's files; the same rune the same
  letter across the words: `ecl::rune_word`); nothing from
  the wheel or the game in the repo. Other games' PROTECTION: skipped.
- **AD&D 1E Rules** (Tom, 2026-11-17; `CYD_ADND_RULES`, `rules::adnd`,
  Settings::rules_off / rules_off2 - each rule its own switch, on by
  default, Original Games turns them off): rules of the 1st edition books the
  originals left out - not mistakes in their code, so not Game Fixes. Since
  v0.209.0 these entries below are AD&D 1E Rules, not Game Fixes: Magic
  Missile (PoolRad's own level / 2 off), A multi-class's hit points (Multi-
  Class Hit Points), Pool's Flame Tongue (Magic Items), Darkness's and
  Treasures' (and since v0.226.1 Secret's) clock and age (Age with Time -
  the originals age everyone a year only when the clock's years reach 100;
  Curse / PoolRad / Gateway / Champions at 256), Darkness's Power Word Kill,
  Protection from Evil / Good against blows. Every other "Game Fixes" entry
  of this section is its own switch (`rules::Fix`; its name in
  `rules.cpp kFixes`). Money (Coin Exchange - also Pool at a paid service
  in the highest coins, `play::counter_pool`; Share returns the highest
  coins) and Flasks of oil burn are **Enhancements** since v0.209.1 (Tom,
  2026-11-17: "Flasks of oil are non-magical and as ordinary as a Molotov
  Cocktail"; `rules::kEnhCoins` / `kEnhOil`).
  - **Thrown Weapons**: a hurled weapon takes Dexterity's missile bonus to
    hit and no Strength (DMG p.64 "Strength Bonus Considerations" /
    "Dexterity Penalty And Bonus Considerations"; PHB p.9 - corrected
    2026-11-27, it gave Strength's damage before). The originals give darts
    and javelins (ITEMS flags 0x10 without melee's 4) neither, PoolRad's no
    Dexterity (`rules::recalc`). A weapon both melee and thrown (dagger,
    hand axe, spear: flags 4 and 0x10) keeps Strength to hit and damage in
    melee; thrown at one not next to the thrower its to-hit takes
    Dexterity's missile bonus in place of Strength's, and its damage no
    Strength (the originals keep Strength) unless **Thrown Strength** (an
    Enhancement, Tom 2026-11-27, `rules::kEnhThrownStr`, Settings key, on by
    default) is on: then every thrown weapon adds Strength's damage - darts
    and javelins too (`combat::attack`,
    `rules::thrown_hit_shift`; the party's members - monsters' records are
    their own). Darts throw 3 a round in every game (the ITEMS file's 6 half
    attacks - as the originals).
  - **Level Drain & Restoration** (v0.215.0; Tom, 2026-11-23; `rules::kAdndDrain`, every game with a drain or
    Restoration - all but Secret and Champions): the books' rules (DMG p.119, PHB p.53) - the highest level drained,
    a dual-classed human's former levels included (ties: the class whose level needs the most experience), a
    multi-class's second level from another class, the hit points that level gave, experience down to the middle of
    the level below; Restoration gives back the level drained last with its hit points, experience at least that
    level's start, and cures Feeblemind (spell and temple). What the saves don't keep - each level's hit points and
    each drain - is in the engine's level book `_CYD/<folder>/LEVELS.TXT` (`engine/levelbook.*`, by name; training
    writes the hit points); a level it lacks: the hit points max / the levels held. The game's own bookkeeping (lost
    levels 0xE7 / 0xE8, best levels) kept too, so the rule off still restores. Left out (Tom): the 1 day / caster
    level limit, the 0-level person (no level left = dead as the originals), rising as undead, ageing. Rule off: the
    originals' routines (checked against them run in Unicorn). Checks: sweep `behave levels` ONLY=adnd (A1-A8
    against the books, 1500 characters a game; fails in all seven games with ADNDOFF=200), fight_check R21 (the
    rule in fuzzed fights: the book's lines against the levels and hit points lost).
  - **Raising the Dead**: Raise Dead and Resurrection always work and take
    nothing - no Constitution, no hit points, no limit (Tom, 2026-11-27: "due
    to the nature of the game" - PHB p.12's point of Constitution, its limit
    of raisings by the starting Constitution and its Resurrection Survival
    roll are left out on purpose). The originals take a point for Raise
    Dead (spell and temple: Secret's, the Darkness-type temples) - kept with
    the rule off. The generic temples since v0.210.1 as their
    GAME.OVR routines (Curse 0x51AA, Champions 0x5880, PoolRad 0x4B22,
    Gateway 0x607E; `CureFacts::temple_raise`): a point of Constitution -
    PoolRad its one Constitution, the others only the one IN USE (back at
    the next working out, as the original's) - and, at Constitution 14+
    after it, the maximum hit points cut by (max - rolled) / the levels
    weighted (fighters Con - 14 a level, others 2 at 16+, else 1); at 17+
    only fighters (Curse / Champions also a fighter level past the hit dice
    count, Gateway a former fighter). Nothing worked out after it.
    Darkness's Resurrection costs nothing in the original either way.
- **Quick Actions** (Tom, 2026-11-09; switch `CYD_QUICK_ACTIONS` -
  section 11): the player may stop a Quick character's melee, missiles,
  spells, items, moving, Turn Undead or guarding, and have it bandage a
  dying friend first thing in its turn; Spells ticked is the originals'
  Magic On (Alt-M) for that character alone, the originals' flag is the
  whole party's for one fight. With its defaults (all but Bandage First
  and Spells) Quick is the original's (Magic Off, as every fight
  starts) - but for Missile (v0.196.6, Tom): a loaded bow / crossbow /
  sling whenever no foe is next to it, chosen again at each step, where
  the originals rate it against the melee weapon once a turn; with the
  switch off the original's choice. With the switch off there is no
  Magic On (no Alt-M key). The
  party's NPCs get switches too (the originals' NPCs are always the
  computer's, spells and all): with their defaults (all but Bandage
  First) they act as the originals'; unticking limits them - a thing the
  originals had no way to do. (Not a difference - a fix of
  the engine, round 12, 2026-11-09: the computer bandages in its
  move-and-attack step in every game, after morale, items, the pending
  spell, Turn Undead, spells and the weapon - Curse GAME.OVR 0xC829 in
  0xC7EC, Secret 0xDC94, Gateway 0xDEC1, Treasures 0xB575, Darkness
  0xA71B, as Death Knights / Champions / the Dark Queen; PoolRad's
  computer never bandages - its bandage routine 0xA806 has only the
  menu's caller. The engine bandaged at the turn's start in the six DAX
  games until then.)
- **Pool's camp has Fix** and **every game has the Cheats tab** (Tom,
  2026-11-01; switches `CYD_CAMP_FIX`, `CYD_CHEATS` - section 11; its
  Trainer and the Max Hit Points switch since 2026-11-06, `CYD_MAX_HP`).
- **Every game** (Tom, 2026-10-31): a one-choice "PRESS ENTER TO
  CONTINUE" menu goes on with any key or a tap, movement keys included
  (the originals wait for Return); after a script moves the party, the
  position line shows the new square at once (the originals keep the old
  one until the next step). Also (Tom, 2026-10-31): every fight starts
  without Quick (Pool keeps it in record byte 0x198 for the next fight);
  typed fields show a cursor (Pool's script questions, the coin
  questions show none); the highlight stays on a list while a question
  asks about its line (the originals - Pool, Gateway, Darkness's vault -
  draw the list unlit then). Spell lists (Tom, 2026-10-31): a list opens
  on its first spell with Memorize (not Exit) lit, a turned page's first
  spell; the highlight stays on the spell picked after Memorize
  (Darkness / Gateway / Pool start on the page's last spell, and Pool
  goes back to the list's start after each pick); "Memorize these
  spells?" starts on Yes (the originals: No, Gateway Yes). A menu left
  by Exit starts on its first word when shown again (the shop's Buy, not
  Exit). The Dark Queen's fight move line "Undo Done" starts on
  Undo (the original lights neither); Trade's and View's party picks box
  the chosen member as the party menu does (the originals: white letters). Pool's rest
  menu "Rest daYs Hours ..." lights each whole word (the original: from
  capital to capital). The party menu shows its highlight from the start
  in every game (the originals light none until a key; Tom, 2026-11-01);
  a camp line too long for 40 columns (Pool's "Camp: " with Camp Fix)
  drops the prompt's trailing space. Spells chosen to memorize stay chosen when the
  camp breaks before they are learnt - an interrupted rest - and the next
  camp's Memorize asks "Memorize these spells?" with them (the originals
  forget them; features.h `CYD_KEEP_MEMORIZING`, Tom 2026-10-31). A
  guard asleep, held, paralysed or stunned strikes no one stepping next to
  it, nor does a stunned fighter get a free attack on one leaving its side
  (Tom, 2026-11-01).

- **Secret of the Silver Blades** (v0.94.0): its party menu's Initialize
  Mouse/Joystick isn't shown (nothing to set up: taps are the mouse);
  when BLADES.CFG's save folder (C:\SAVE\) isn't on the card, the card scan
  makes it (as the original makes it at its first save) and MOVES the saves
  beside the game files (GOG's sample party, ours from before) into it - one
  place for the player's saves; the original then sees the engine's saves
  (Tom, 2026-11-29; play::prepare_game - never at Play's start: a card not
  scanned since keeps them beside the game). v0.244.0's copies: removed beside
  the game when the same bytes are in SAVE (a different one stays, logged).
  Its temple's Raise Dead: as the original since v0.116.4 (a point of
  Constitution, own and in use, the maximum hit points kept - DOSBox).
  Heal's two lines show together (rows 21-22), the original one after the
  other. (v0.109.0's Delayed Blast Fireball at once: as the original
  since v0.116.0.)
- **Gateway to the Savage Frontier** (being built): its party menu's
  "initialize JoyStick/Mouse" isn't shown (its rows stay where the
  original puts them) and the menu's own "SELECT" isn't printed; the
  party menu's selected member is drawn white, the cursor line as the
  other games'. Add also lists saved games' members (as Curse's). In the
  wilderness the movement keys step and turn without choosing Move first
  (the original's arrow keys need its move mode; the side-steps and Area
  do nothing there), and a tap on a square beside the party's arrow turns
  that way, on the square ahead steps. After coins are put down from View
  (the vault's Deposit, Drop) its Encumbrance shows the new load at once
  (the original only when View opens again). No original mistake against
  AD&D found so far (none behind Game Fixes yet).
- **Controls and screens**: taps on menu words, list lines and combat
  squares; on-screen keys (movement pad, cursor keys - Up / Down / Left /
  Right / Select - Game, Look, and on 320x240 Map: the area map over
  the game screen until the next tap; Tom confirmed Map 2026-10-10); a
  fight's own keys while a fighter moves or aims by hand (the 8 directions
  and Select); the 480x320 Enhanced Map/Party Display strip (map - black, walls 1 px, doors
  a 3 px band a pixel short of each end so the wall line shows there,
  secret doors an S on the wall line, the party a bright green arrow -
  Tom, v0.84.0); while the 320x240 Map is up the movement keys move the
  party and the map follows (Tom, v0.84.0; a step that starts a message,
  menu or fight brings the game screen back); the Game menu (Journal, Journal PDF, Sounds, Options, Logs, Exit Game - no Esc key in the game, Tom 2026-10-12);
  a tap on the 3D view toggles 3D / Area; in Pool's wilderness the
  movement pad's Forward / Side-step Left / Side-step Right / Turn Around
  are its arrow keys (north / west / east / south; the turn keys do
  nothing, as there's no turning there) and a tap on the square north,
  east, south or west of the rider steps there.
- **Secret doors on the map** (v0.84.0): the GEO data has no secret-door
  mark (nor the Gold Box Companion's docs), so the engine takes a
  passable side whose wall type is drawn as the area's ordinary wall - a
  type at least four times as often solid as open on that map - to be a
  secret door (the 3D view shows a plain wall there). Most maps have a
  handful; it's a guess from the data, not the games' own notion.
  v0.214.2 (Tom, 2026-11-22: the kobold caves' marks were wrong, and
  marks must show before the party finds them): whether such a side lets
  the party through is up to its square's step script, so each one's
  script is run DRY as a step that way would run it (`ecl::Vm::probe` -
  only jumps, compares, arithmetic, SAVE / GETTABLE / AND / OR; the
  scripts' memory and the machine put back after each; a print, menu,
  fight or a character's record ends it as "can't follow"): a side whose
  script sets 0x7EC9 to 0xFF is drawn as a wall, the rest (and any the
  party has walked through) get the S (`play::map_secret`, worked out
  again after every script run while nothing waits). Checked in DOSBox:
  the caves' 8,4 N refused, 7,3 S / 3,4 E / 4,4 W / 5,1 N walked through
  (rock in the 3D view - real secret passages), screens identical. The
  Walk Test still marks every one. Decided (Tom, 2026-11-22, after
  gamebanshee's kobold-cave map showed none): the S stays on every side
  the game lets the party through that looks like wall - the caves'
  ballista nests (7,3 / 8,3 / 9,3, 3,4 / 3,5, 4,1: "A RUINED BALLISTA
  LIES HERE."), which the walkthrough draws as solid, and 6,1 S / 5,1 N,
  which it draws as a wall / a door (all walked through in DOSBox).
  v0.222.2 (Tom, 2026-11-27: the Enhanced Map/Party Display's maps drew archways as doors): **archways** - a passable side whose
  wall type's picture is see-through in its middle (`view3d::archways`: each type drawn head-on, near, over two
  backgrounds - the central 40% across, lower 60% down, at least 60% showing through) is drawn as an opening, the
  wall line's middle half away (`play::map_arch`; the board's map, the port's Enhanced Map/Party Display). Found by comparing the
  cluebooks (tools/cluebook): Curse's Yulash types 1 and 13, Champions' map 80 type 2 - stone and brick arches;
  stairs and portcullises are not (drawn dark / barred, not see-through).
  v0.222.3 (Tom, 2026-11-27, from mock-ups): **the map's look** - a door leaves a quarter of the side's wall at each
  end; an archway's opening narrower, a serif across the line where each piece of wall ends, a pixel of wall clear of
  the corner; the secret door's S turned on a wall running up and down; **one-way doors** (a side passable from this
  square whose twin on the next is solid - from the map's own bytes): half a door on the side they open from, an arrow
  in the next square pointing away from the wall (legend "One-way"); locked codes 2 and 3 one red; the party's arrow
  fitted between the square's walls a pixel clear of each, a two-pixel tip where the room across is even.
  v0.223.0 (Tom, 2026-11-27): **the cluebooks' maps** (`engine/cluebook.*`; the PortMaster port's and the Android
  app's Enhanced Map/Party Display - their switch): each known edition's maps (`cluebook_tables.cpp`, made by tools/cluebook/
  maketable.py - pages, the grid as drawn (degree-3 polynomials: the scans curve near the binding), the name's box;
  positions only, plus the names the books' OCR misread) cut from the player's own PDF at the scan, straightened,
  with the area's name read from the PDF's text; `play::map_source` names the map shown. No legend words under the
  map (Tom: the symbols say it).
  v0.253.0 (Tom, 2026-11-30): **Developer Mode** for the PortMaster port and the Android app (`play::dev_*`,
  play_dev.inc; the boards never turn it on): on at the exploring menu - the game saved into a front end's folder
  (snapshot's files, no slot), the game's save folder fenced (`plat::write_fence` / `fenced` - each platform refuses
  writes, removals, renames and new folders there; the game's Save says "No Saving In Developer Mode!"); off - that
  save loaded back (`dev_restore`, anywhere but a fight or the camp). `dev_maps` (each script block that loads a map,
  from the ECL files - not the Dark Queen yet), `dev_jump` (the area and block as a NEWECL, then the square),
  `dev_move`, `dev_portals`, `dev_where`, `dev_options` (No Random Encounters: every fight skipped as if fled;
  Walk Through Walls: any side inside the map). Playsim DEVTEST / DEVJUMP.
  v0.257.0 (Tom, 2026-11-30: "shown at the game's places"): **Champions' Flying Citadel** (GEO3:96) as a map drawn in
  pieces - its page 25's separate drawings each put where that part lies in the game's map: the hall and the Main
  Tower, the Western / Eastern Towers' rooms, the Second Citadel's 2nd Sublevel, 1st Sublevel, Bottom Sublevel and
  Courtyard; the towers' seventeen level boxes are three in the game (9,8 / 9,10 / 11,10 - the stairs' script sends
  every tower's levels through them by its own level count), drawn as the Western Tower's Level 2 and 3 boxes ("Tower
  Levels") and the Wind Captain's Chamber. Its keys (P Citadel, Q. Second Citadel) by the parts' squares.
  v0.252.0 (Tom, 2026-11-30: "lay out the maps the way the cluebook has them"): **maps laid out as the place
  really is** - the games pack a place's parts into one 16 x 16 map joined by doors that move the party
  (`play::map_portal`); a book may draw it as it lies (Curse's Teshwave ruins: 24 x 15). Its Map row is the book's
  grid (w x h); `cluebook::Layout` (`kLayouts`, `layout()`, `laid()`) puts each game square on it (kNowhere: the book
  doesn't draw it there) - made by maketable.py from tools/cluebook/layout/rows.json and the regions' placing.
  v0.228.0 (Tom, 2026-11-28): **maps drawn in pieces** - a cluebook may draw one 16 x 16 map as several pieces
  (Curse's Tilverton City and Thieves' Guild its halves, the Sewers three strips, the Wizard's Tower five levels side
  by side, Haptooth and the Cave of the Dracolich on two pages, the Dagger Falls Dungeon and Caverns interlocking):
  a table row a piece's rectangle (`Map::x0 .. y1`, the map's own coordinates), the rows of a map in a row; make()
  puts them together into the one picture, the margin's numbers drawn by the engine (the pieces' own run on - the
  Sewers' rows 16 - 47); each piece's name with its squares (the Enhanced Map/Party Display names the piece the party is in).
  Found by tools/cluebook/piecefind.py / assign.py / piecewarp.py (pieces_<game>.json, checked by eye).
  v0.229.0: pieces drawn inside other maps' blank places too (Curse's Shrine of Bane in Zhentil Keep, the Temple's
  Level 2, Oxam's Tower round Dagger Falls; Champions' Throtl Temple, Kernen Base; Knights' Cekos; PoolRad's Sorcerer's
  Island; Secret's Dungeon Levels 2 / 1); the margin's numbers in the book's own ink.
  v0.231.0: squares a book leaves blank that the game has walls in (a castle's maze, a tower's other side) are drawn
  by the engine from the game's own map in the book's ink, on a faint dotted grid like the book's (table rows with
  page 0; the front end gives the map through `Sink::map`); Pools of Darkness's maps (19), more of Secret, Pool of
  Radiance and Champions.
  v0.233.0: pieces drawn apart on a page or unwrapped across the map's edge, a spread's second picture (`Map::pic`);
  153 of the games' 199 maps have their cluebook's picture.
  v0.239.0 (Tom, 2026-11-29: "go ahead with #1"): **the Dark Queen's** (its Steam cluebook) - GEO.GLB's maps, 10 x 10
  to 39 x 20 squares, several levels packed in one (Luminari's pods, the Palace's rings, Hawkbluff's levels): `Map::w,
  h` (16 x 16 for the rest), `Map::geo` = `kGlb`, the block GEO.GLB's id; the picture (w + 2.2) x (h + 2.2) squares;
  `play::map_source` names "GEO.GLB" and the id. No grid printed in that book, so tools/cluebook/queen.py (search: a
  map's walls against the page's lines, any size and place; table: grids fitted from the walls, each piece cut to the
  squares its page shows, the rest left to the engine) from pieces_QUEEN.json (our own area names). 15 of its 20 maps
  (36 levels and areas); not found: Naulidis, the Air Bubble, Hulderfolk Wood, Aldinanachru's Ground / Guest Room
  Levels, the Tower of Flame's Levels 0 / 3, the Abyss, Hawkbluff's Level Three / Dungeon (the books' drawings and
  the game's maps differ, or a map the search misses) - their squares drawn from the game's map.
  v0.241.0 (Tom, 2026-11-29: "work on the cluebook markers" - the keys first): **the maps' keys** - each map's
  numbered entries read from the player's own PDF at the scan (`cluebook_keys.cpp`, made by tools/cluebook/legend2.py
  and keys.py: for each edition, the key sections' maps and each entry's boxes on its pages - positions only;
  `Sink::key` hands each entry's words out, a fix table for the OCR's misreads - `kKeyFixes`). The Dark Queen's first
  (14 maps, ~400 entries); the other books' layouts next. The front ends show them (the port's Key view, the app's
  legend button).
  v0.242.0: Pools of Darkness's and Champions' keys too; a key section for part of a map (Pools of Darkness's minis,
  Zhentil Keep / Mulmaster, Throtl / its Temple - `KeyMap::rect`); entries whose numbers the OCR lost (Champions'
  bold numbers: the line stands in with ink before it) placed by their order; "14 & 15" / "16,17" one entry
  (`Key::label` "14,15"); every book's glued small words split ("ofthe", "ofTyr").
  v0.246.0: Death Knights', Pool of Radiance's and Treasures' keys - their labels' ways ("8.", "10 .", "1,", "6-8.",
  Kalaman's "X.", "44." / "4E." / "Al ." for 4, "I" for 1, a tens' 1 cut off by the scan's edge, a number misread out
  of order placed by its order); PoolRad's "Map Locations" and Treasures' "Events" sections named by their page,
  joined to the maps drawn there (keys.py PAGEJOIN); `TextReader::set_column_gap` (a map's labels beside a column
  never joined to its lines); an entry's words up to 4 KB.
  v0.247.0: Secret's, Curse's and Gateway's keys - every Steam book keyed (the GOG books the same scans); a page's
  ornament read as marks dropped from an entry's words; a key box by the page's MediaBox (Secret's cropped pages).
  v0.248.0: the Dark Queen's "of petrification" fix after the glued-word split.
  v0.265.0 (Tom, 2026-12-05: "be smart about selecting the best PDF ... get smarter about reading / processing PDFs
  that are not recognized immediately"; his OK for the engine's part): **books recognised by their contents** - a
  cluebook is read from one file or its parts in order (`make(parts, n, ...)`, kMaxParts 4 - GOG Secret's comes in
  two); its edition by page count and first map page's shape, then CHECKED - two map pages' maps' game walls
  (`Sink::map`) on the page's drawn lines clearly more than on the pages beside them (`row_score`: the ink under its
  walls' sides less under its open sides, read on a small darkest-kept grey copy of the page; `page_score` the mean of
  a page's rows); else each edition's map pages looked for near where it has them (as far off as the page counts
  differ, and 3 more), a page taken when its score is 0.06 or more, 0.04 and half again above the next best near it,
  in the book's order; a page found off the move of its found neighbours (which agree) put at their move when its
  walls lean there, else dropped; a page between two found with one move (at the book's ends: the two found before /
  after it) put there unless its walls lean away; the edition when half its map pages with walls to check (three at
  least - Secret's big areas have none) are found by their walls and its pages are its shape (2%: Steam's Secret table
  on GOG Secret's pages lines up all but a few pixels). Every book tried as every other game's: two to four pages of
  12 - 28 found at most, none taken. Keys follow each page's move (`Found::at_page`). Every step's outcome to the scan's log
  (`Sink::note`). Checked on Tom's books: every known one makes the same maps, names and keys as before; copies with
  a page taken out before, a page added, a map page taken out, Treasures without pages 2 - 3, Steam Gateway without
  its first page, GOG Gateway with one added, GOG Secret's two parts and a copy of them without page 2, Steam Secret without page 2 - the same maps pixel for pixel (a map whose page
  is gone missing, said so); Champions' book as Knights', a manual as a cluebook, the parts swapped: not taken.
  Found with it: Steam Gateway's pages are one-ink pictures (/DeviceN [/Black] - a sample is ink): its maps had come
  out white on black (`pdf::Image::ink`); a book saved again by a shrinking tool keeps its JPEGs inside Flate
  (/Filter [/FlateDecode /DCTDecode]) - inflated first (`pdf::jpeg_data`; the Project's compressed Steam Secret book:
  no maps, now 25).
  **A journal scan saved again** (the same): each picture its table cuts from known by its size and its stream's
  length (`journal_sigs.cpp`, tools/journal/pagesigs.cpp from Tom's copies - sizes only), found in the copy in the
  table's order (`journal::recognise`, `make(..., page_at)`): a copy with a page added, taken out (one no entry is
  on), saved again - the same JOURNAL.DAT; a used page missing: not taken (its entries would be).
- **Secret's outdoor fights** (v0.210.0): Secret has no terrain table
  (our facts); the engine read its flags from leftover memory, so its
  outdoor fields varied with what was there before (found by the toggle
  checks: a run's results changed with its folder's path length). Now no
  flags - plain ground and the default scatter. Its own builder: TODO.
- **Treasures' flask of oil** (v0.210.0): its shops' "flask of oil" is
  type 87 (Curse's 86); Flasks of Oil now burns there too
  (`profile items.oil`).
- **Flasks of oil burn** (Tom, 2026-10-12: "the flasks of oil should do
  fire damage"): the originals make a thrown flask a plain 2d6 blow
  (ITEMS row 86); here its blow counts as fire, so a troll it brings down
  stays down (as one killed by a fire spell) - v0.87.2. Two throws a
  round and no splash, as the originals (Tom: no splash in either game).
- **Magic Missile** (Tom, 2026-10-11): (level + 1) / 2 missiles of 1d4 + 1,
  always hitting - the AD&D rule, Curse's code too; Pool's code was read as
  level / 2 (nothing at first level). All on one target, as both games.
- **View Character's icon portrait** (switch `CYD_ICON_PORTRAIT`).
- **Game Fixes** (switch `CYD_ITEM_FIXES`, Tom, v0.90.0; named Item Fixes until v0.139.0 - Tom, 2026-10-23: the originals' behaviour stays in the game, every fix behind this switch): Pool's Flame
  Tongue is the AD&D sword (Long Sword +1 Flame Tongue, as Curse's); the
  original's is a plain +2 sword whose Use casts Find Traps.
- **Pool's SPELL (ECL 0x3B, "who has it memorized")** (Game Fixes,
  2026-11-01; START ovr4 +0x2C03): the original's search never runs - its
  "found" byte is left uninitialised and holds the ON GOTO before it's
  target high byte - so it always answers the first member, place 1: the
  Kovel mansion's Cast Knock opens the lock whoever knows Knock. With
  Game Fixes on, everyone's memorized spells are looked through ("NO ONE
  IN THE PARTY HAS THE KNOCK SPELL!" when no one has it).
- **Pool's ECL CLOCK (0x34)** (Game Fixes, 2026-11-01; START ovr4
  +0x2AC1): the handler fetches its operand by an index byte it never
  sets (left over from the GOSUB before it), and the clock stays put -
  the nomads' escort to their hut (ECL7 block 17, the op's only use) takes
  no time. With Game Fixes on, the minutes the script asks for pass.
- **Pool's spell 56 at training** (Game Fixes, 2026-11-08; GAME.OVR
  0x276CA): its new-spell list takes a spell's slot count from record
  0xB1 + 3 x class + level for any level - Pool's one 7th-level spell (56,
  a cleric's) reads 0xB8, the low byte of the character's experience value
  as a monster, and is offered when that isn't 0. With Game Fixes on, no
  7th-level spell is offered (AD&D's Pool clerics never reach one).
- **Pool's hired NPCs' share of the coins** (Game Fixes, 2026-11-07;
  GAME.OVR ovr6 +0x12E8): before a treasure's results page each okay NPC
  takes its share ("<name> takes and hides his share.") - coins / shares
  of each coin, the quotient kept in a byte, so above 255 a share it
  takes only the low byte's worth. With Game Fixes on, the whole
  quotient.
- **A computer's Cure Light Wounds on a body** (Game Fixes; Curse and
  Pool - coab's find_healing_target, Pool GAME.OVR ovr14 +0x1BF8): with
  no one of its side under 8 hit points next to it, the original's
  healer takes a body lying beside it (a party member down) whatever its
  side - a monster cleric heals a fallen hero. With Game Fixes on only
  its own side's (`combat::heal_target`).
- **Saving throws below 0** (Game Fixes, every game; found by the status
  matrix, 2026-11-01): the original adds the d20 and the bonuses in a
  byte compared unsigned, so a total below 0 wraps round to a save made -
  a 2 rolled with -4 (blinded, a bestowed curse) saves. With Game Fixes
  on a total below 0 is a save failed (`combat::saving_throw`).
- **The anemone's squirt** (Game Fixes; the Dark Queen's 0xD4, DQK.EXE
  0x52CF3): the original squirts the record in [0xAD67] - during a blow,
  the attacker, the anemone itself - for 3d4. With Game Fixes on, the one
  it hit is squirted.
- **The green hag's shapes** (Treasures' 0x8C, GAME.OVR 0x245F6; not a
  fix): the original loads five combat pictures (CPIC 0x26-0x2A) at the
  fight's set-up and gives her one of them at random each time she
  "changes form". The engine says "changes form" / "changes back" at the
  same moments but keeps her own icon - five more icon pictures a fight
  is memory a classic board doesn't have to spare.
- **The stench** (Game Fixes; Champions' / Death Knights' ghast 0x4F, the Dark Queen's 0x89,
  the effects sweep 2026-11-13): both originals give the -2 to hit
  (Champions 0x76, the Queen 0x94) to the stench's holder each time a foe
  fails its save - the ghast fights worse, its victims not at all. With
  Game Fixes on the one affected gets it, as AD&D's ghast
  (`combat::special`).
- **Protection from Evil / Good against blows** (Game Fixes, every game;
  the rule tests, 2026-11-01): the originals work the spell's -2 to hit
  out before the attack roll and then drop it - only its +2 to the saves
  counts. With Game Fixes on an evil (good) attacker is -2 to hit one
  warded (the spell, or next to a 10' radius one), as AD&D's spell says
  (`combat::attack`); the 10' radius one's +2 to the saves of those next
  to it also only with Game Fixes (the originals' 10' radius effect, 0x2D,
  runs 0x08's handler - its holder's alone; Darkness's 0x2E is 0x09's).
- **Saving throws worse at a higher level** (Game Fixes; the level rule
  tests, 2026-11-01): the originals' save tables have rows worse than the
  level before - the paladin's 8th level poison 9 after 8 at 7th (Curse,
  Secret, Champions, Darkness, Treasures, Gateway), Darkness's and
  Treasures' thief at 19th the 13th-16th row again (10 9 8 13 9 after
  9 8 6 12 7). With Game Fixes on each save is the best of the class's
  rows up to its level (AD&D: none worse for a level gained;
  `classes::class_bonuses`).
- **The Dark Queen's saves past 18th level** (Game Fixes; the level
  value tests, 2026-11-01): its saving throw routine (DQK 0x62A0A) keeps
  the level to 21st, but its table's rows for 19th-21st are empty - 0,
  so from 19th level every save is made. With Game Fixes on those levels
  keep the 18th's row (`classes::saving_throws`).
- **Secret's paladin at 15th level** (Game Fixes "Paladin's 15th Level";
  one of the Gold Box Companion's fixes, 2026-11-30): Secret's class table
  asks 2,460,001 experience for 15th; the PHB (p.24) has 350,000 a level
  from 12th on - 2,450,001. With the fix on, 14th to 15th takes the 13th to
  14th step (`classes::Tables::exp_needed`). Toggle check X20.
- **The Dark Queen's paladin's spells past 18th** (Game Fixes "Paladin's
  Spells Past 18th"; a Gold Box Companion fix, 2026-11-30): the original
  keeps one 4th-level cleric spell past 18th; the PHB's table (p.24) gives
  two at 19th, three from 20th (`classes.cpp` queen_slots). Toggle check X21.
  (The Companion's other two - the Dark Queen's saves past 18th and Gateway's
  thief skills wrapping - were fixed already.)
- **The Krynn games' paladins' hit points** (Game Fixes; the level value
  tests, 2026-11-01): Champions' and Death Knights' training (GAME.OVR
  0x24D43) gives the fighters' Constitution bonus and the fixed gain past
  the hit dice to fighters, rangers and knights - the knight in Curse's
  paladin's place - so a paladin gets neither (past 9th level 1 a level,
  the least). With Game Fixes on a paladin is a fighter for both, as
  AD&D's (`create::secret_hp`); the Dark Queen's own already does.
- **A multi-class's hit points** (Game Fixes, every game; Tom,
  2026-11-06: "you calculate each class' hitpoints as if they were a
  single class, then total up all the classes and divide by the number of
  classes"): the originals share one sum - Curse / Gateway / Pool add the
  Constitution figure for every class held (Curse / Gateway: a 1st-level
  ranger doubles the running sum) and never give a multi-class the
  fighter's 17+ extra; Secret's family and the Krynn games split the dice
  and the Constitution separately (a byte, unsigned); past a class's hit
  dice its fixed gain replaces the whole sum. With Game Fixes on
  (`create::multi_hp`): each class gains what a single class of it gets
  in that game - its dice (the better of two rolls; Pool's one roll, at
  1st level at least 2/3 of the die), plus the Constitution figure a
  single class of it gets (fighters / paladins / rangers and the Krynn
  knights from 17: +3 at 17, +4 at 18 ...; Pool: a fighter +1 over 16
  and +1 over 17, its rangers and paladins none, as its single classes;
  the Dark Queen's own table), or past its hit dice its fixed gain (3 / 2
  / 1; the Dark Queen's by its experience row), at least 1 - summed over
  the classes gaining and divided by the classes held (rounded down, at
  least 1). Creation: every class's 1st level; a training: the classes
  it trains (one in a hall in Curse and Gateway - their programs'; every
  ready class at once in the other games' halls (v0.211.10) and the
  silent training at creation; **Training Every Class**, a Game Fix
  (v0.211.11), trains every ready class in Curse and Gateway too), so over the
  levels a class adds its single-class hit points divided by the classes
  (a remainder lost at each training, as the originals round). Example:
  a fighter / thief, Constitution 18 - each fighter level (d10 + 4) / 2,
  each thief level (d6 + 2) / 2. The dice's part goes to the rolled hit
  points (record 0x12C) the same way; Modify's bounds use each class's
  own figure. Dual-class / human class change: unchanged. Max Hit Points
  (section 11) puts the dice at their highest in the same sum.
- **Thief skills below 0** (Game Fixes, every game; the level value
  tests, 2026-11-01): the originals add the Dexterity's minus to the
  level's base in a byte, so a skill the minus takes past 0 wraps round
  (a human thief of Dexterity 9 at 1st level: move silently -5 = 251%,
  never failing; coab's reclac_thief_skills is the same). With Game
  Fixes on such a skill is 0 (`classes::thief_skills`).
- **Held by a free attack mid-step** (Game Fixes, every game; the fight
  fuzzer, 2026-11-01): a fighter paralysed, put to sleep or stunned by the
  free attack of one it steps away from still takes that step in the
  original (coab's move_step_away_attack: only one out of the fight
  stops); with Game Fixes on it stays where it is and its turn is over.
- **A bounced bolt's length** (Game Fixes, every game - Lightning Bolt,
  the lightning stroke, Tyranthraxus's and the breath bolts through
  `combat::bolt_path`; Tom, 2026-11-01: "a lightning bolt has a specific
  range ... it should go exactly that far and no farther"). The
  original carries its count of half squares from one leg to the next
  (coab's sub_5FA44 var_3D) and adds 8 for a bounce within 4 squares of
  the caster, so after a bounce it goes on by the difference of two
  legs' lengths: of 2,900 random bounced bolts (scratch model) about
  half went within a square and a half of their length, 22% shorter,
  14% longer, and 3.6% - two walls a leg's length apart - bounced for
  ever (the fight hung, v0.167.1). With Game Fixes on the bolt goes
  exactly its length from the square aimed at: every square passed
  counts (straight 2 half squares, slanted 3; a square is within it
  while half squares / 2 <= length - the games' range measure), also
  after a bounce and a square passed again (anyone there hit again);
  the turn at a wall's face costs nothing; no 8 more near the caster.
  Off: the original's path - but a bolt the original would bounce for
  ever runs its path only until the squares really passed reach its
  length.
- **Experience awards held at 2,147,483,647** (2026-11-30, party::exp_plus): the originals add past it and the
  number turns negative (Gateway, DOSBox) - only the Character Editor's no-limits values reach it.
- **Money** (Game Fixes, `rules::fixes()`; Tom, 2026-10-31: "All money is
  convertible ... the innkeeper should accept any combination of coins";
  Pool, Curse, Secret, Gateway - the games with AD&D's five coins at the
  games' own rates, copper 1, silver 10, electrum 100, gold 200, platinum
  1000 copper - Pool's 2:9 payer, Gateway's CALL 0x80F / DS 0x104C; 1e's
  20 silver a gold, not 2e's 10). The originals: some script prices
  compare the paying member's platinum alone (Phlan's inns and harbour,
  the tavern's wager, Curse's ECL4 block 35 "THAT'LL BE 1 PLATINUM
  PIECE", Gateway's platinum prices - it trades up first itself; Secret's
  vault takes platinum only) - 30 gold and no platinum is "YOU DON'T
  HAVE ENOUGH PLATINUM."; Pool's shops pay from
  the coins' worth but set the rest back as platinum and odd gold,
  dropping what's under a gold piece; a payer pays from their own coins
  or the counter's, not both; selling a gem drops the odd gold. With Game
  Fixes on: a script's first look at a member's coins (0x7CBB-0x7CC3)
  finds them made the highest coins worth the same (`ecl::Vm::coins_touch`;
  a first write only marks them - a script setting a coin outright keeps
  the rest), and the coins a script touched are made the highest again
  when it ends (`coins_done`: a reward in copper becomes gold); shops,
  temples, Id and training (`play::shop_pay`, `rules::pay_any`) take the
  price from the payer's coins, what they lack from the counter's, with
  exact change; after a buy / sale / take / share the coins are the
  highest (`rules::coins_up` - never more coins, the carried weight goes
  down by the coins saved; gems and jewellery as they are); Take weighs
  coins as they will be. Off: as the originals. Champions by its own
  worths (v0.236.0, DS 0x0F46: silver 1, copper 5, bronze 10, platinum
  25, steel 50 - its prices in steel; the silver weighs nothing and is
  kept as it is; `rules::set_coin_worths`). Not for the one-coin games
  (Darkness, Treasures, Death Knights, Dark Queen).
- **Pool's race checks** (Tom, v0.85.1): Pool's program never gives its
  scripts the character's race (they read a memory word nothing sets: 0),
  so two checks never matched. The engine gives the race, so they work as
  written: in Podol Plaza (ECL1 block 18) a passing patrol stops the party
  with a chance of 5% + 5% for each human in it (the original: always
  5%); in the Temple of Bane (ECL1 block 24) each member gets a chance to
  find its trap doors - 1 in 5 while searching, +1 in 5 for an elf or a
  half-elf (the original: elves and half-elves no better, and nobody finds
  them without searching).
- **Saving a game** (Tom, v0.85.5): "Saving to slot A..." on the menu
  line while the card is written (the originals: "Saving...Please Wait").
- **Pool's training, a magic-user with no spell left to learn**: the
  original writes the "learnt" mark to spell 0's place, which is the
  record's maximum hit points (they become 1 before the level's gain); the
  engine just learns nothing.
- **Pool's healed land** (after the pyramid): the wilderness icons show
  their healed colours at once; the original recolours them a few pixels
  at a time while panning the map from the city to the pyramid.
- **The journal**: the entries are pictures the board makes from the
  player's own journal PDF (Steam / SNEG: text and pictures from its Gold
  Box Companion files) and shows when the game mentions one (the next tap
  opens it; switch `CYD_JOURNAL_POPUP`); the whole PDF as a book. The originals only print "read entry
  N".
- **Copy protection**: never asked.
- **The demo**: a tap or key stops it (switch `CYD_DEMO_TAP_STOPS`).
- **Add Character**: Curse also lists the members of saved games ("NAME
  from saved game A"); Pool lists the Pool of Radiance characters straight
  from the player's Pool of Radiance folder on the card too (the original
  needs them copied into Curse's save folder) - **the standard for every
  game's import from the game before it** (Tom, 2026-10-10); Hillsfar
  characters can't be added (not one of the engine's games) (switch
  `CYD_MORE_CHARACTERS`).
- **The icon editor's big preview** (switch `CYD_BIG_ICON_PREVIEW`).
- **The game font** (switch `CYD_CLEAR_FONT`): the engine's own Clear font
  (upright, bold letters with lower case), Clear Caps (its capitals only)
  or the player's Pools of Darkness font instead of the game's own;
  changeable mid-game.
- **The icon gallery** (switch `CYD_ICON_GALLERY`): the icon editor opens
  on ready-made icons, heads, weapons and colour schemes to tap; the
  original's Parts / colours / Size menus are behind Edit, and their Exit
  goes back to the gallery instead of straight to "Is this icon ok?".
  With the player's Gold Box Companion on the card its combat icons can be
  picked too (kept by name in the engine's ICONS.TXT, not in the save).
- **Sound**: Tandy (default), PC speaker or off, with a Volume key in
  the engine's Settings (- / + in 5% steps, 0% muted; 2026-10-24).
  Pools of Darkness (its effects are samples, ZOUNDS.DAX): Tandy is the
  Tandy 1000 SL / TL's DAC (the samples as they are - the Sound Blaster's
  too, the GOG setting); the EX / TX driver's 16 chip volumes (TANEXTX.COM)
  aren't offered. A new effect waits for the one sounding, as the
  original's, but the game goes on meanwhile (the original stops until
  the earlier one has ended - and with the PC speaker, whose driver plays
  in the foreground, during every effect); one waits at most (Tom,
  2026-10-19: OK - the board's sound task plays it beside the game).
  **Recorded sounds for the older games** (Tom, 2026-10-24; none of the
  originals could): with Game Sound on Darkness / Gateway / Treasures,
  Pool, Curse, Secret and Champions play each effect that game has a
  match for as its recording - its ZOUNDS.DAX read from its own folder as
  each one sounds (as that game does; Gateway at its own rates), waiting
  for the recording before it as there - and the rest (Curse's title
  sound, 13 / 14 from scripts; any that doesn't read) as their own Tandy
  sound, the two mixed. The magic hit without stars plays the one with
  stars and a sling's shot the arrow (not the miss, as Darkness /
  Gateway themselves would).
- **Saving**: the GOG files' save folder on the card, as the game.
- **Monsters of one kind share one item list** (a group's): one archer's
  arrows, a wand's charges are the group's (the original gives each copy
  its own - RAM).
- **The Strength spell's 18/xx** is worked out from what the items left;
  the original adds to the 18/xx in use, so it grows a little with every
  recalculation (the engine recalculates far more often).
- **The giant strength potion on someone already stronger than 21**: the
  original's effect then holds an unset byte (anything); the engine gives
  their own Strength (no change).
- **Thief skills**: the original adds to every skill a value it never sets
  (whatever was on the stack - the GOG sample party's thief has +7 on all
  eight); the engine adds nothing (the table's skills).
- **Pool's Strength effects** (v0.89.0): the original keeps the Strength in
  the record and, in the effect in force, the Strength it replaced (the
  others wait with their own); the engine keeps the character's own
  Strength and what each effect gives, and the Strength in use is the
  most of them - so when the effect in force ends while a weaker one is
  still running, the original drops to the weaker one (even below their
  own) and the engine keeps their own. Its files are written the
  original's way (the same for Friends' Charisma). Putting Gauntlets of
  Ogre Power away takes off a strength effect giving 18/00 (the
  gauntlets' own first); the original takes the first strength effect
  when the Strength in use is 18/00 (it can be a spell's). Dispel Magic
  on these effects reads the engine's data (the original's holds the old
  Strength).
- **Secret's Delayed Blast Fireball** (v0.116.0): the original keeps the
  blast as an effect on the caster (0x64, its rounds) that sets it off
  when it ends - shown in View's effects; the engine keeps the blast with
  the fight and shows no effect. The computer's casters set it off at
  once (the original's choice for them not checked).
- **Secret's vault** (v0.115.0) keeps up to 64 items (the treasure's
  list); the original's holds as many as its memory takes. A vault item
  of type 0x49 (none in the game) is followed in the file by as many
  records as its count: the engine reads past them and doesn't keep them.
- **Secret's Move** (v0.113.0): its exploring menu starts with Move, and
  only in that mode (the menu line just "Exit") do the original's arrow
  keys move the party; the engine shows the same menu and mode, but its
  movement keys move the party in either (the cursor keys work the menu).
- **Secret's own mistakes, fixed with Game Fixes on** (v0.120.1;
  `rules::fixes()` - Game Fixes off plays them as the original):
  the +1 to hit with bows and short / long swords goes to elves only
  (Secret's program gives it to every race); a cleric's +10% experience
  needs Wisdom 16 (Secret's and Darkness's: 15 - v0.136.0, Darkness
  the same with Game Fixes); a paladin casts at his level - 8
  (Secret's: 6th level always); Harm leaves 1d4 HP (Secret's wraps to
  250+ damage when HP is under the roll); Invisibility's -4, Blink's
  miss and Dispel Evil's -7 count at the attack roll (Secret's phases
  run them before it - they never do); the Strength spell gives a
  paladin 18/xx (Secret's: none). v0.124.0: Displacement (and its
  cloak) makes the first attack miss (Secret's handler runs only at its
  wearer's turn - never); the Periapt of Health keeps disease off
  (Secret's handler is empty); the Constitution save bonus of dwarves,
  gnomes and halflings counts (effect 0x61 is in no phase of Secret's);
  a dwarf's or gnome's -4 when giants attack counts (Secret's is set
  before the roll, which overwrites it); Constitution's hit points are
  signed (Secret's unsigned division turns a multi-class's penalty into
  a large gain) and a level gives at least 1 (the Dark Queen's training,
  ovl 0xB +0x380E, has the same two - the same fix since 2026-11-01,
  `create::queen_hp`); Sell's overload test
  weighs the coins it pays (Secret's weighs the price in gold); a pile
  with no count joins nothing (Secret's swallows it).
- **Secret's scroll bundles** (v0.224.0; `engine/bundle.*`, GAME.OVR read
  2026-11-28): Join on a scroll ties the character's scrolls into a
  "Bundle of N Scrolls" (type 0x49, up to 10; "Bundles are limited to 10
  scrolls.", "There are no similar items to join with."); Use lists every
  spell of its scrolls ("in Bundle"), a cast takes the spell off the first
  scroll holding it, a used-up scroll leaves, the last two left become one
  scroll; Halve gives its first half to a new item after it (one: that
  scroll); Id refuses ("Fool! You must remove them from the bundle
  first!"); Sell pays half its value; Scribe, rest time and cancel walk
  its scrolls; saved (.STF, VAULT.DAT) as the bundle's record followed by
  its scrolls'. Another game reading Secret's files leaves bundles out,
  scrolls too (Darkness's import). Kept as the original: its weight is its
  weight word (the count at its last Join / Halve) x the count - **Bundle
  Weight** (Game Fix): one a scroll; parting with a bundle whose scroll is
  being scribed asks nothing (its test reads the bundle's own bytes) -
  **Bundle Scribe Warning** (Game Fix): "is it Okay to lose it?" as a
  scroll does. A plain scroll being scribed asks before Trade / Drop /
  Deposit / Sell (GAME.OVR 0x28222 - the engine didn't ask before).
  Secret's Join on an uncounted item: "That cannot be joined with other
  items." Old age after a fight (GAME.OVR 0xB772, when someone aged - haste):
  each race's greatest age from that routine's compares, Treasures' screens.
  **Darkness's ending movie** (Tom, 2026-11-28): the original's can't be
  stopped (VACE's keys never come on in FINAL); the engine's ends at a
  second tap - the first is ignored so a stray tap doesn't lose it. The
  intro is as the original's.
  **Monsters' Items** (Game Fix; Tom, 2026-11-28): Darkness's, Treasures',
  Death Knights' and the Dark Queen's computer never uses a magic item -
  their item routine is an empty body or never keeps its pick (round 8) -
  kept; with the fix on the computer (monsters, NPCs, Quick characters with
  Items ticked) uses them as the earlier games' does (the d7 of tries, the
  readied items that cast a spell, the first with a use).
  Death Knights' camp Blink adds its effect and says nothing (DOSBox,
  2026-11-29) - kept; **Blink's Words** (Game Fix; Tom, 2026-11-29): "NAME
  is blinking", the word the program has for it.
  Secret's ring of fire resistance takes 2 a die off fire damage a die at
  a time in a byte (GAME.OVR 0x1266B), so 1 - 2 wraps to 255 - kept;
  **Fire Ring Damage** (Game Fix): 2 a die off, at least 1 a die. Its saves
  routine (0x3C644) reads a thief's row for its former level - 0, the
  table's empty first row (10 7 5 9 6), for every thief - kept; **Thieves'
  Saves** (Game Fix): no row 0, a human's former classes count.
- **Darkness's race adjustments at creation** (`rules::fixes()`): its
  program tests the race list's last line (human) instead of the race
  picked, so dwarves' Con +1 Cha -1, elves' Dex +1 Con -1 and halflings'
  Str -1 Dex +1 never happen; with Game Fixes on the engine applies them
  (AD&D's), off as the original.
- **The Krynn games' race adjustments at creation** (`rules::fixes()`):
  Champions' and Death Knights' roll code (GAME.OVR ovl 0xA4 +0x1680 /
  ovl 0x61 +0x1586) has the races' own - dwarves Con +1 Cha -1, elves Dex
  +1 Con -1, half-elves Dex +2, kender Str -1 Dex +2 - but tests the race
  list's loop counter (human), so they never happen (DOSBox: Champions'
  kender keep their Dex); with Game Fixes on the engine applies them.
- **Darkness's new characters' item count** (record 0x1A6): the original
  writes 3 whatever its kit holds (a magic-user's 4); the engine writes
  the count (loading counts the file in both).
- **Darkness's Drop** (camp's Alter): the member leaves the party list
  as "NAME bids you farewell." shows; the original shows the message for
  its delay first, then redraws the list.
- **Darkness's memorized spells** (v0.128.0): the original has 141 places;
  the engine's spell rules use Curse's 84, so a character can hold 84
  memorized spells at most there (the GOG party: 4 to 30). Saves keep
  all of them.
- **Darkness's Power Word Blind** (`rules::fixes()`): the original's
  handler works out (1d4 + 1) rounds, x 10 when the HP total is under 51,
  and never uses it - the blindness gets the spell row's time, 0: for
  good. With Game Fixes on the engine uses the worked-out time; off as
  the original.
- **Darkness's Power Word Kill** (`rules::fixes()`; Tom, 2026-10-23): the
  original goes by HP max - the first target of 11-60 alone, else every
  one of 10 or less, no total. With Game Fixes on the engine uses AD&D's
  rule by hit points now: the first of 11-60 alone, else those of 10 or
  less up to 120 in all; off as the original.
- **Darkness's dragon fear** (`rules::fixes()`; Tom, 2026-10-23): the
  original's "terrified" (-2 to hit and damage) has no time and isn't
  among the effects a fight's end takes away, so it stays after the
  fight. With Game Fixes on it ends with the fight; off as the original.
- **Darkness's bulette** (`rules::fixes()`; Tom, 2026-10-23): its ability
  0x63 sets its second attack slot to 8 half-attacks one round in four
  (1d4 = 1; else 4) - the leap with all four feet - but the original writes
  the slot's count over it at once, so it never leaps (a bite and two
  claws every round). With Game Fixes on the leap takes (four claws of
  3d6 that round); off as the original.
- **Darkness's Remove Curse** (`rules::fixes()`): its handler takes off
  effect 0x2B (a disease's weakness) instead of the curse 0x24 (Secret's
  same handler takes 0x24); with Game Fixes on the engine takes the curse,
  off as the original.
- **A new game's vault** (Darkness, Treasures, Gateway; `rules::fixes()`;
  code review 2026-10-31): the original leaves the vault in use
  (TMPVAULT.DAT / VAULT.DAT) as the last game left it - a new party
  (created, or brought from the earlier game) finds the old one's coins
  and items (DOSBox, Darkness: the file untouched by the start and
  BEGIN). With Game Fixes on a new game starts with an empty vault; off
  as the original.
- **Darkness's Monster Summoning, big monsters** (`rules::fixes()`): the
  original tests only the square next to the fighter (GAME.OVR 0x30139)
  and a monster of size 2-4 may stand over someone or a wall with its
  other squares; with Game Fixes on all its squares must be free plain
  ground. Off: as the original.
- **Saving** (code review 2026-10-31): a save's files are written under
  temporary names (`name~`) and renamed over the slot's only when all are
  written - a failed write leaves the slot as it was. The files' bytes are
  the original's.
- **Darkness's exploring menu's place** after a script: taken from the
  last menu's (its routine's restart as the engine sees it - not checked
  in DOSBox).
- **Darkness in 256 colours** (the boards with PSRAM): the original's
  VGA mode; on the classic boards its EGA mode (both the originals'
  own). The palette changes with the canvas (the whole screen shown
  again), as the VGA DAC does. The Gold Box Companion's icons (EGA) in
  the icon gallery use the palette's first 16 entries.
- **Darkness's and Treasures' clock and age** (Game Fixes): the
  originals' clock ages no one until its hundredth year (then everyone a
  year); with Game Fixes on everyone is a year older each year of game
  time. Off: as the originals.
- **Treasures' camp menu with the Crown** shows the program's word list as
  it is ("... Fix Crown Ex": its 41-byte field cuts Exit) - as the
  original (DOSBox shows the same).
- **Treasures' PROGRAM 4** (a ship's passage): the engine runs the camp's
  Fix (the healers' rest and healing) where the original does its own
  copy of it; an interrupted rest only ends it.
- **Treasures' romance**: a character the story sends away (LUCK 104 / 116)
  leaves the party as Remove would (the original's ovl 0x83 entry 0x2A,
  not traced further).
- **Champions' thief skills by race** (`rules::fixes()`): the original
  reads each race's thief adjustments from the row of the race before it
  (DS 0x3970); with Game Fixes on each race takes its own row; off as
  the original.
- **Champions' knights' saves** (`rules::fixes()`): after its class loop
  the original's former-class check runs with the loop's last index (the
  knight's) and a former level of 0, so every knight takes row 7's level-0
  saves (11 10 10 14 11) when lower; with Game Fixes on the knight's own
  level's row; off as the original.
- **Champions' bozak stun**: the original gives the stun lasting (no
  time); the engine ends it with the fight (added to the fight's end
  list) - its own end isn't traced.
- **Champions' baaz**: the weapon comes back after the fight unreadied
  (the original copies it back as it was).
- **Champions' kapak**: its acid pool (a ground of its own, 1d6 rounds)
  lives in the engine's cloud list: where it lay on a stinking cloud and
  goes first, the cloud's ground comes back there (the original shows the
  ground under both); a cloud and a pool going in the same round show only
  "The air clears a little..." (the original says each). The computer's
  fighters walk into acid as the original's do (no check).
- **Death Knights' thief skills by race** (`rules::fixes()`): its table
  is Champions' and read the same way (a kender's row runs into the
  Dexterity table); with Game Fixes on each race its own row (as
  Champions'); off as the original.
- **The music** (2026-11-14, 5b): the AdLib versions are played whatever
  Game Sound is (the originals played their music only on an AdLib /
  Sound Blaster, with that card's effects), at the Volume's level; Music
  Off in Settings turns them off. 16-bit 22,050 Hz recordings of the
  emulated chip, not a live chip (the DAC boards play them in 8 bits).
- **Gateway's stirge and squid** (Game Fixes): their holds never hurt in
  the original (the stirge's goes at its next step, the squid's per-turn
  handler is in no list); with Game Fixes on the stirge drinks 1d4 a turn up
  to 12 hit points (AD&D's) and the squid squeezes 2 x 1d2 a turn (its
  handler's dice), its turn going on. Off: as the original.
- **Gateway's sounds** (Game Fixes): its player plays a magic hit (3) and a
  sling's shot (6) as the miss (ZOUNDS.DAX has no blocks 3 and 6); with
  Game Fixes on the magic sound (4) and the missile's (12). Off: as the
  original.
- **The menu highlight** (all games; Tom, 2026-10-24; features.h
  `CYD_MENU_HIGHLIGHT`): a white box round the whole highlighted word -
  Treasures' original draws white letters (its menu line and lists), its
  words' first letters white anyway; a new menu starts on its first word -
  Darkness's and Treasures' originals carry the last menu's place into
  the next (past a short menu's end its last word); the same menu or
  question shown again starts on the word picked last - the originals
  start creation's "Reroll stats?" (Pool's "Keep this character?"), the
  next fighter's menu, a menu back from the one it opened afresh. Kept as
  the originals: questions start on their game's word (No; Darkness's /
  Gateway's Yes; Treasures' scripts' Yes), Darkness's menus with a place of
  their own.
  The party menu (Tom, 2026-10-24: Treasures showed no character, so
  View's character was a guess): the selected member in the white box in
  every game (Treasures' original marks none; the others white letters -
  the exploring panel keeps those), and Treasures' menu line in the box
  from the start (its original: white letters).
- **Curse's former clerics turning undead** (Game Fixes; rules_round4_facts.md
  T1): a human who was a cleric and whose new class has passed it turns
  undead (as the original); the original takes the table's column for
  levels 1-8 from the present cleric level - 0 for them, column 0 (the
  row before's last entry) - with Game Fixes on the column is their
  cleric level's.
- **The Dark Queen** (queen_facts_4.md): its multi-class clerics' Wisdom
  13 rule never fires in the original (a test that can't be true); with
  Game Fixes on the engine applies it. Its fights' Move
  is offered as a word (the original's arrow keys start a move, the word
  never shows - no arrow keys on the 320 x 240 menu row). Add's list of
  Death Knights' saved games' members ("NAME from saved game A", the
  engine's words). Its overland of Taladas (queen_facts_5.md 13): the
  movement keys step as Champions' (Forward north, the side-steps east /
  west, Turn Around south, the turns north-west / north-east - no
  south-east / south-west key; the original's eight arrow keys). Colour
  cycling on 256-colour screens (v0.238.0; DQK.EXE 0x18661 / 0x18B6E): a
  picture's colour entry carries up to 12 records {flags, rate, first,
  count} (hlib::cycle_record) - each range turns one place every `rate`
  ticks of the program's 72.8 Hz clock (flags bit 0: entry k takes k + 1's
  colour, else k - 1's), its first turn rate - 3 + random(8) ticks after
  it is read; a load drops the ranges it touches unless its records are the
  same ones (their clocks run on); they run on every screen (the original
  turns them in all its waits). The overland maps' water, surf and lava,
  the titles, some event pictures, wall sets and fight fields; none in 16
  colours (the original's EGA mode has no DAC). Its icon picker: a tap
  on a cell picks it (the original: the arrow keys - the cursor keys do
  that here too); the cells' light grey is EGA 7 (the original's VGA
  blue-grey not found in its files).
- **The difficulty's to-hit in Secret and Death Knights** (Game Fixes;
  round 11): their attacker-against-target roll (GAME.OVR 0x36E88 /
  0x30D42) means to add the difficulty's +2 / +1 / 0 / -1 / -2 to the
  party's rolls (as Gateway's, Darkness's and the Dark Queen's do) but
  compares a constant, never the difficulty - nothing is added. With Game
  Fixes on the engine adds it (Secret's Level 0-4, Death Knights' 1-5 -
  area word 0x4CF4); off: as the originals.
- **Death Knights' Feeblemind** (Game Fixes; round 15): its spell
  (GAME.OVR 0x2E610) gives the row's effect 0x44 - in Death Knights its
  monsters' drain-2 (whoever holds it drains 2 levels from those it hits)
  - and calls that effect's handler (0x1D3F8) at once: the victim's own
  target loses 2 levels; no Intelligence / Wisdom change, no spell lost.
  With Game Fixes on: Darkness's Feeblemind (Intelligence / Wisdom in use
  3 at once, the spells being memorized forgotten, the spell under way
  lost; no effect); off: as the original.
- **The Dark Queen's DAMAGE saves** (Game Fixes; round 15): its script
  DAMAGE (DQK.EXE 0x4256F) on the whole party or a random member takes
  half on a failed save and the whole on a made one (with flag 0x10;
  none without) - the selected member's branch the other (AD&D) way
  round. With Game Fixes on all three as the selected one's; off: as the
  original.
- **The Dark Queen's to-hit hooks** (Game Fixes; round 16 - DQK.EXE's hook
  switch 0x7202, handlers DS 0xBEE8 + 4 x effect): Invisible to Animals
  (0x45) takes 4 off the roll when its HOLDER's own flags & 0x45 and the
  holder doesn't see invisible - with Game Fixes on, the attacker's flags
  and sight; the gnomes' dodge (0x30) has an empty handler - -4 against
  an attacker of flags & 0x20 only with Game Fixes; Dispel Evil's -7 and
  the protections' -2 come before the d20 (event 0xB) and are lost - with
  Game Fixes they count; a coughing target's AC is recalculated, which
  loses its Shield (AC 3 at worst, the front only) - kept with Game Fixes.
- **The Dark Queen's 0x83 damage** (Game Fixes; round 18 - DQK.EXE
  0x543D8, the hoopak's effect - item type 67: Dawnshine's, ITEM.DAT 45,
  214, 215): at each roll past a 1 its handler rolls the blow's damage -
  next to the target 1d6 + Strength's damage + the weapon's plus + 2,
  further off 1d4 + the plus + 1 - and the blow then writes its own
  over it (the die is rolled and lost). With Game Fixes on the blow does
  the handler's damage; off: as the original (the weapon's own).
- Smaller things kept from the originals although they look like bugs are
  NOT differences: they're listed as quirks in the facts docs. Round 15's:
  the computer's step needs its cost strictly under the moves left (all
  DAX games but PoolRad - a last step that would use the moves up is never
  taken). Round 17's (no new Game Fixes): the computer keeps its target
  while it is seen even behind walls and out of reach (every DAX game's
  finder); Champions' taunted take the kender only when it stands first
  in the finder's list; the on-hit specials need damage in Secret,
  Darkness, Treasures, Champions, Death Knights and the Dark Queen (a
  0xB8 holder's always) but not in PoolRad, Curse, Gateway; the Dark
  Queen's 0x83 works out a hoopak's damage that the blow then throws away
  (only its to-hit counts), a blind attacker's own stored AC drops 4 at
  each blow until it is hit, and DAMAGE before any fight makes a Magical
  Cloak fresh on a roll of exactly 0. Round 18's: at no moves left the
  computer never strikes, even one next to it (every original's AI loop
  goes to its move-and-attack step only with moves over 0, else to the
  guard); its guard is no guard - the turn just ends - when it is held,
  has a missile weapon readied (range over 1) or has no moves left; the
  Dark Queen's finder tries as many times as its list holds (not 20),
  rolls once before the tries, and its taunted (0x8C) take the kender
  without a roll only from a list of 20; the Dark Queen's 0xFF-class
  spells (2, 4, 7, 38, 40, 44, 56, 66, 68, 72, 76, 103, 104) leave its
  caster level unset (res 0xB4E0) - read only by the magic resistance
  roll (0x6FDD): stack garbage, not reproducible - the engine's 12.
  Round 19's (no new Game Fixes): an NPC on the party's side (control
  byte 0x80+) may refuse a step - a d100 plus the morale routine's last
  figure under the party's health figure, it guards instead (every DAX
  original but PoolRad's, and the Dark Queen's; the d100 is rolled for
  monsters too); a magic-user (class 5 - not a multi-class) that isn't
  running never steps toward its foe: with no armour readied in Curse,
  Champions, Death Knights, Secret (unless a human past its former
  class's level) and Gateway (there it guards next to its foe, steps
  AWAY at 2-3 squares, comes on from further off), armour or not in
  PoolRad, Darkness, Treasures and the Dark Queen; Darkness's, Treasures'
  and the Dark Queen's morale figure has no 102 test ((control & 0x7F) x
  2 up to 254 - a high control never flees), and Bless's +5 wraps past
  255; the Krynn games' Yell skips the held (each game's own held list -
  Death Knights' lacks the snake charm 0x33); the Dark Queen's caster
  level is res 0xB4E0 for every spell (29 calls, the overlays' too) -
  its 0xFF-class garbage also sets Protection from Good's and Bestow
  Curse's durations; its packed levels' cap of 31 (charms, clouds,
  Prayer) is moot (no caster past 31 casts them).
  Round 20's (no new Game Fixes - AI choices, not AD&D rules): the
  computer's spells are each original's. PoolRad, Curse, Secret,
  Gateway, Champions: d7 rounds of three random picks judged by the
  spell's row - priority (byte 13) reaching the round's level; a heal
  spell (3; Gateway 3 / 58 / 71) with no one hurt near it is judged as
  one at the enemy and, chosen, finds no target: "Spell Aborted", the
  spell lost, the turn over (a monster cleric can waste its Cure Light
  Wounds); a spell for itself (byte 14 = 0) always a use; else any enemy
  within reach, seen or not, and with an area (byte 15) no friend near
  ANY candidate failing a save (byte 8 = 1: friends not asked; PoolRad:
  any friend there, no save); the memorized list skips place 0 in all
  but PoolRad and Gateway (Secret's / Champions' monsters list a spell
  there that the computer never casts); places being memorized are
  picked but never cast (the originals read a row past their tables).
  Darkness, Treasures, Death Knights, the Dark Queen: the memorized
  spells sorted by priority, the first with a use (each game's own
  per-spell tests - checked against the originals' routines run in
  Unicorn), then a d100 over 4 x the fighting classes' levels (fighter,
  paladin, ranger; the Krynn games' knight too) and a d5 up to its
  priority - else no spell this turn; the Dark Queen's magic resistance
  over 40 decides by tiers (over 130 no use) and forgets the globes'
  test. The targets: the finder at the spell's reach (not the target
  kept), twice 20 tries (Darkness / Treasures a scan from a random
  place, the Queen its own); the by-priority games' single target must
  pass the use test, else aborted; aim 15 is one target; their area
  spells (aim 9-14) centre where their area finder puts them (Darkness
  GAME.OVR 0x22976 = Treasures 0x2AC37, Death Knights 0x23207, DQK.EXE
  0x2960A): the square within reach whose area sums the most use tests
  (a friend -10, the Queen's -40), checked against the originals run
  (`combat::ai_area_centre`). Ours: a spell with a casting time that
  finds no target aborts at once (the originals abort as it goes off);
  the Dark Queen's morale figure is kept from fight to fight (0
  at the start, as its BSS) - follows.
