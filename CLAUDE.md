# CLAUDE.md - working rules for this repo

CYD BYOG Pool of Radiance Series Engine: runs SSI's Gold Box games (Pool of
Radiance, Curse of the Azure Bonds, Secret of the Silver Blades, Pools of
Darkness) on ESP32 "Cheap Yellow Display" boards from the player's own DOS game
files on SD ("bring your own game"). Design and roadmap: `docs/SPEC.md`.

Repo: `tomtombombadil/CYD-GoldBoxGameEngine` (renamed from
CYD-BYOG-PoolRadSeries by Tom, 2026-10-30; no forward from the old flasher). Web flasher:
https://tomtombombadil.github.io/CYD-GoldBoxGameEngine/
Reference repo: `tomtombombadil/CYD-Classic-Games` (Tom's, MIT) - board files,
HAL, CI, flasher and UI rules come from there; copy from it freely.

## The Map / Party panel (Tom, 2026-11-28; renamed 2026-11-30)
- **The engine's map / party / battle panel: "Map / Party" on screen** (a menu, a key, a help text - the boards'
  Companion Views key "Map / Party", the 5.0" strip "Map / Party Strip"; the PortMaster port's and the Android app's
  panel the same), **"the Enhanced Map/Party Display" in documents** (Tom, 2026-11-30 17:15: "The docs might need
  more explicit name"; it was "Crystal Ball" 2026-11-28 - 11-30 - every old mention rewritten, history included).
  Never "Companion" in a menu, a help text or a new document line: the Gold Box Companion (GBC - Steam's `GBC`
  folder, its Game.dat journals, its icons) is someone else's program and keeps its name. Older entries here and in
  SPEC say "the Companion" for both; code names (`companion.*`, `CYD_COMPANION_VIEWS`, `panel_*`) stay.

- **The battle map with hit points** (Tom, 2026-12-05 15:52 - 16:07; as the Gold Box Companion's): the Map / Party
  battle view shows every fighter's **hit points in its box**, each box **its real footprint** (1 x 1, 1 x 2 tall -
  a troll -, 2 x 1, 2 x 2: the engine's `combat::squares` sizes 1 - 4; `play::PanelDot` had cut them to 1 / 2), the
  walls and obstacles as now. **No switch** (the original's Aim showed any target's name, AC and hit points).
  **Nothing the party can't see is drawn** (invisible, hidden, otherwise undetectable foes). Colours: **red foes,
  green the party, blue allies** (the party's side, not in the party - charmed, summoned); **a box's fill drains
  as its hit points go** (0: the outline alone) - never another colour for health; **status marks** on the box.
  **Zoom levels**: one showing most of the field (no numbers), then levels where the numbers read. **Android: pinch
  to zoom, drag to pan, double-tap steps the zoom; a tap on a fighter: a card with what the game's Aim tells**
  (name, hit points, AC, the readied weapon, condition); a room too small to pinch in (a phone): zoom buttons.
  **The view follows the action until the player pans or zooms - then it stays where they put it.** Controllers /
  handhelds: a Select combo for zoom (Tom suggested Select + R2 / L2 - Select + R2 is already GBC music's pause:
  to settle). The maximised map mode applies in a fight. Mock-up first, then build (engine: footprints, hidden foes,
  the card's facts; PM: the handhelds' view and combo; app: touch, card). Mock-up:
  https://claude.ai/artifact/UyH1Hc7uz9v1yiWBkM4bAM (to Tom 2026-12-05 16:1x).

## The developer
- Tom works on **Windows** with VS Code + PlatformIO. Never give Linux/bash
  commands in instructions for him; use the PlatformIO GUI or PowerShell.
- If a Python tool is ever needed on his side: always a venv, and
  `python -m pip install`, never bare `pip install`.
- He does not want to repeat instructions. Anything decided goes in this file,
  `docs/SPEC.md`, or `THIRD_PARTY_NOTICES.md`.
- **Never wait on a player to report back** (Tom, 2026-12-05: confirmation of a fix is "a VERY rare case"): no
  TODO line, note or plan that depends on a player confirming a fix or sending another report. Fix from what is in
  hand; a report that comes in is new work then.
- **The task list** (Tom, 2026-10-12: "start keeping a list of tasks we
  need to do - both you and me"): `docs/TODO.md` - Tom's and Claude's open
  items. Add anything either of us must do (questions for Tom, checks
  Claude wants, follow-ups) the moment it comes up; tick it off with the
  version that did it; sync it to the Project (claude/TODO.md) with every
  push, like SPEC. Never ask Tom the same thing twice: it's on the list.
- **Game order** (Tom, 2026-10-17): the original series first -
  Secret, then Pools of Darkness - then the Savage Frontier (Gateway,
  Treasures), the Krynn games last (Dark Queen's TLB / GLB format is the
  only new storage; Darkness and Treasures are DAX with VGA pictures).
- The other games (survey 2026-10-12): the Project's
  claude/other_games_facts.md - 16-colour: Pool, Curse, Secret,
  Champions, Death Knights, Gateway; 256-colour VGA: Treasures, Darkness,
  Dark Queen, Unlimited Adventures (the last two a newer TLB / GLB
  engine).
- **Boards and games (Tom, 2026-10-12)**: the original series - Pool,
  Curse, Secret, Darkness - must be complete and playable on a basic
  (classic ESP32, no PSRAM) CYD. Gateway's VGA mode (v0.254.0, SPEC 6e: each picture's colours 16-31,
  the wilderness water flowing) on every 256-colour screen, its EGA mode on the classic boards.
  Darkness (and Treasures) run there in
  **their own EGA mode**: their setup offers EGA / Tandy / VGA, and in
  EGA the original draws the same VGA pictures in 16 colours - each
  palette entry's EGA nibble kept in the picture itself, no dither, no
  palette programming (checked pixel for pixel in DOSBox, v0.118.0:
  Darkness with POOL4.CFG's graphics line E; `pic::draw_vga_block`) - the
  engine does what the original's EGA mode does (facts from the player's
  EGA.DRV / program, never copied). Unlimited Adventures: on NO board
  (Tom, 2026-10-24) - its folder is passed over by the scan and an old
  scan's library entry dropped (`library.cpp`). **Dark Queen** (Tom, 2026-10-12: "not completely wipe
  Dark Queen off the basic CYD builds just yet"): it has an EGA choice
  at install - try it there in its EGA mode when we get to it. Decided
  (Claude, 2026-10-24, facts: the Project's claude/queen_facts.md): every
  board reads the GOG VGA files; the classic boards draw them in 16
  colours through each picture's own EGA table (the EGA install's
  pictures are exactly that, checked pixel for pixel) - not the player's
  EGA install, no conversion at the scan. Its storage: `engine/hlib.*`. **ESP32-S3
  and ESP32-C5 boards with PSRAM are added (v0.88.0)**: the 4.0" ST7796
  480x320 capacitive S3 board (env `cyd40s3_st7796_cap`; Tom's arrives the
  week of 2026-10-12 - he uses a capacitive stylus on it) and the 2.8"
  ST7789 resistive C5 board (`cyd28c5_st7789_res`; Tom has two). There
  the VGA games run in 256 colours. Board facts: the Project's
  claude/board_facts.md; SPEC 5d.
- **The repo can change under you** (Tom, 2026-10-12: he edits README.md
  on GitHub): `git fetch` and merge origin/main before every push, and
  never push over his edits (no force pushes; check README.md's changes
  before touching it).
- Tom plays with a Nintendo DS Lite stylus with firm presses - NOT a finger.
- Play-test reports (Tom, 2026-11-10): while he play-tests he types each
  issue as he finds it - every message is its own problem. Never fold two
  reports into one fix; a fight's pace is the Speed option's alone.
- Refer to boards by size + display driver + touch type, never vendor codes.

## Gemini's starting files (reviewed 2026-10-06)
- Kept unchanged in `docs/archive/gemini/`, NOT built. Review and reasons:
  `docs/gemini-review.md`. Don't revive that code; its formats are wrong.

## Decisions (Tom, 2026-10-06)
- Game names: PoolRad, Curse, Secret, Darkness. Target = the GOG releases
  (their DOS files and their journal PDFs).
  Short names to Tom (Tom, 2026-11-06) - never "Pool" / "Pool's" (vague):
  PoolRad = Pool of Radiance, Curse = Curse of the Azure Bonds, Secret =
  Secret of the Silver Blades, Darkness = Pools of Darkness, Gateway =
  Gateway to the Savage Frontier, Treasures = Treasures of the Savage
  Frontier, Champions = Champions of Krynn, Knights = Death Knights of
  Krynn, Queen = The Dark Queen of Krynn.
- Controls: tap what the game shows (menu words, list lines, combat squares);
  keys only for what isn't on screen - one row of 8 under the game on
  320x240, a 3x3 pad + keys under it on 480x320 (SPEC section 4). Exploring
  keys include Side-step Left / Right (same checks as a step into that
  square). Pad = numeric keypad: 7 / 9 turn, 8 forward, 4 / 6 side-step,
  2 turn around (Tom). 320x240 row (Tom, 2026-10-07): Side-step Left,
  Turn Left, Forward, Turn Right, Side-step Right, Turn Around, Area, Esc.
- Play Test follows the real games, not test shortcuts: locked doors stop
  the party ("Locked." - Bash / Pick / Knock since v0.60.0, door_facts.md), the 3D
  view comes back when a script redraws it (CALL 2E10) or the party moves.
- Copy protection: skipped - never asked, treated as answered.
- Later: Krynn, Savage Frontier and FRUA in this repo, after the four games.
  Keep game-specific code behind a per-game profile so they fit.
- 480x320: the game screen stays 1:1 (never scaled for play) with a Gold Box
  Enhanced Map/Party Display panel (auto-map, party HP, spells) to its right; controls below.
- Build order: Curse of the Azure Bonds first, then Pool of Radiance, Silver
  Blades, Pools of Darkness.
- Journal (Tom, 2026-10-09; replaces the browser converter of v0.10.0,
  which is removed): the BOARD makes the entry pictures from the player's
  own GOG journal PDF during the card scan, using per-PDF rectangle tables
  in the firmware (page numbers and positions only). Entries are kept at
  the scan's resolution and scaled as they are shown (both screen sizes,
  zoom later). The game shows entry N when it mentions it. Fallback (later):
  a PDF viewer to page through / zoom the book, for other editions or an
  unknown PDF. Copyright rule: nothing from the journal (text, pictures) is
  ever distributed - files made on the player's device from their copy are
  fine (SPEC section 7). Built v0.12.0: `engine/pdf.*` (page pictures),
  `engine/jpeg.*` + `third_party/tjpgd.*` (TJpgDec), `engine/journal.*`
  (JOURNAL.DAT, mention finder), `ui/pdfview.*` (the book view fallback,
  v0.13.0), `journal_tables.cpp` from
  `tools/journal/make_table.py` (run on the player's PDF in scratch space;
  check every entry by eye; renders stay in scratch).
  SNEG (Tom, 2026-10-10, v0.70.0): its PDFs are typeset text, so the
  journal entries come from the Gold Box Companion's
  `GBC/Games/<nn. Game>/Game.dat` (`<journal N>` text) + `JE_NNN.jpg`
  (`journal::make_gbc`). Text entries and the book's text pages (Tom,
  2026-10-31) are drawn in the game's look: its own text-screen border,
  black inside, the Settings' Game Font, 8 x 8 cells (Zoom = Normal /
  Large 2x) - INTO the game canvas, the game screen saved to
  `_CYD/SCREEN.TMP` meanwhile (`frame::save` / `restore`,
  `play::text_screen` / `text_line`, viewer.cpp `jg_*`; no switch; the
  old Small / Medium / Large look only as the fallback; SPEC 7). Since 2026-10-31 (Tom: tavern tales said
  "unknown edition"; he wants the book) the scan also reads the PDF's
  own text on the board (`engine/pdf_text.*`, `journal::make_book`):
  BOOK.TXT (the book view shows it as text, a PDF page at a time) and
  the numbered sections Game.dat lacks (tavern tales, proclamations,
  Introduction) as text entries in JOURNAL.DAT - no tables, nothing
  from the journal in the firmware (SPEC 7). Never say "unknown
  edition" for a known journal; name the reference and why.
- Settings / logs (Tom, 2026-10-09; SPEC 5c): the card scan ends at its
  scrolling log until Continue; Settings has a brightness slider, Swap
  Red/Blue with red / green / blue blocks, a Logs key (Card Scan, Restarts,
  Errors), pages with arrows bottom right when keys don't fit. Logs come
  off the board on the card (`/GOLDBOX/_CYD/*.TXT`) or by **Send Logs**
  (Tom, 2026-10-12, v0.86.0, as CYD-Classic-Games: a QR code a phone opens
  as `web/l/index.html`, which emails them to
  cyd.classic.games.logs@gmail.com; `ui/sendlog.*`, `engine/log_pack.*`,
  Nayuki qrcodegen in `engine/third_party/`; SPEC 5c). The Game menu has
  a Logs tab (the canvas parks to the card while it's open). NO WiFi / email (Tom,
  v0.22.0: tried in v0.21.0, ~23 KB of RAM for good - every KB goes to the
  games). Don't link WiFi, BT or other networking libraries.
- Engine Menu (Tom, 2026-10-09): the Play Test's Area key became a Menu
  key (both screen sizes) opening the engine's own tabbed screen: Journal
  (entries met so far) and Journal PDF (the book) now; further engine
  features get tabs there. Area stays on the game's menu line, and a tap
  on the 3D view toggles 3D / Area. The key is labelled **Game** (Tom,
  2026-10-10) so it isn't confused with the cursor keys.
- Journal entries (Tom, 2026-10-10): when the game mentions one, its screen
  stays up to be read; the next tap (or key) opens the entry, and after the
  viewer closes the game still waits for its tap. Never jump straight in.
- Cursor keys (Tom, 2026-10-10; SPEC section 4): the games' menus are small
  for a stylus, so 480x320 has a cursor pad (up / left / Select / right /
  down) beside a 3 x 2 movement pad (Turn Around between the side-steps),
  and Game / Look under the Enhanced Map/Party Display map - NO Esc key in the Play Test on
  either size (Tom, 2026-10-12: a stray tap left the game; Exit Game is
  in the Game menu only) - (no big "Map" heading; the
  area / script / map lines small). Up / Down: a list's highlight (Left /
  Right on the menu line; Up / Down too when there's no list; the party
  list beside a menu line is a list - `play::party_nav`, Tom); Select = a
  tap on the highlighted thing (`play::nav`, `play::nav_point`). New screens
  with lists or menus must take part. A turned page (Next / Prev): Up /
  Down start on the page shown - Down its first line, Up its last (Tom,
  v0.85.4: the spell lists jumped back to the first page). 320x240 (Tom, v0.51.0): automatic
  plus a switch - one row of 9: movement arrows + Menu Keys / Game / Esc
  while the party can move (`play::walking()`), else Left / Up / Select /
  Down / Right + Move Keys / Game / Esc; the switch lasts until walking
  changes. Cursor keys are small text (`ui::key_small`) on both sizes;
  movement keys keep their drawn arrows (never "<<" / "^" characters).
  v0.52.0 (Tom): cursor row order Up, Down, Select (2 wide), Left, Right,
  Move Keys, Game, then Map; Esc went into the Game menu (tab bar's right,
  320x240 only); Map (map over the game screen until the next tap) is
  Claude's pick for the freed slot, confirmed by Tom (2026-10-10).
  v0.66.1 (Tom): every key in the 320x240 row uses the small text (Game,
  Map, Esc too); Select gives 8 px so Up / Down / Left / Right are each
  2 px wider ("Right" fits) - widths change in multiples of 4, and
  Select's text must still fit.
  **Right Hand / Left Hand** (Tom, 2026-11-06; Settings key, default
  Right Hand, not in As Original; SPEC 4): Right Hand puts Game / Map /
  the row switch at the LEFT end of the 320x240 rows (cursor row: Game
  Map Move-Keys Up Down Left Right Select; movement: Game Map Menu-Keys
  + arrows; fight: Game (Map) 7 8 9 4 Select 6 1 2 3) and on 480x320 the
  movement / fight pad left, cursor pad right; Left Hand the other way
  (cursor row mirrored). All placement in `walk_key` (cfg->left_hand).
  Tom, 2026-10-10: Map then Game (Game last on the right); the Game menu's
  Esc became **Exit Game** (out of the Play Test; both sizes). A fight's
  own keys while a fighter moves or aims by hand (`play::fight_pad`): the
  8 directions + Select (Select = end the move / Target) - 320x240 one row
  in keypad order 7 8 9 4 Select 6 1 2 3 + Game (arrows 23 px, Select and
  Game wide enough for their words), 480x320 a 3 x 3 pad in the movement
  pad's place. The map (Companion / Map key): black behind, walls 1 px,
  doors 3 px - v0.84.0 (Tom): a pixel short at each end so the white wall
  line shows there; the party arrow bright green (`style::kParty`);
  secret doors an S on the wall line (no mark in the data: a passable
  side of a wall type mostly solid on that map whose square's step script,
  run dry - `ecl::Vm::probe` - doesn't refuse the step: `play::map_secret`,
  v0.214.2, Tom's kobold caves; marks show BEFORE the party finds them -
  Tom; decided 2026-11-22: every side the game lets the party through
  that looks like wall gets the S, even where walkthrough maps draw a
  wall or solid rock (the caves' ballista nests); SPEC 12); the movement
  keys move the party while the 320x240 Map is up (the map follows).
- Add Character -> Pool (v0.56.0): lists Pool of Radiance characters from
  Curse's save folder (the original) AND the player's Pool of Radiance
  folder on the card (confirmed by Tom, 2026-10-10). The demo stops on
  a tap since v0.64.0 (Tom; the original's can't be stopped).
  Add Character -> Curse (Tom, v0.58.0): also the members of saved games
  ("NAME from saved game A"), beyond the original's .GUY-only list.
  Add Character -> Hillsfar: NOT supported (Tom, 2026-10-10 - Hillsfar
  isn't one of the engine's games); the menu word stays, with a message.
- Tom, 2026-10-10: the Map key (320x240) stays; the demo stops on a tap
  (`CYD_DEMO_TAP_STOPS`); importing characters reads the earlier game's
  own folder on the card directly - the standard for every game (Secret
  from Curse, Darkness from Secret). Every difference from the originals
  goes in SPEC section 12 (keep it up to date).
- Journal viewers (Tom, 2026-10-10, v0.64.0): no title bar; one slim key
  row (about 57% of a normal key) Back | Zoom | Prev | page numbers |
  Next. The page numbers are just "2 of 3" (Tom, v0.66.1: no "Entry N" -
  it's in the picture - and no "Page").
- Stats (v0.57.0): bytes 0x10 + 2i = a stat's own value, 0x11 + 2i = the
  one in use (18/xx the other way round: 0x1D own, 0x1C in use);
  `rules::stats` works the in-use ones out on every recalculation - never
  write the in-use bytes as if they were the character's own.
- Magic Missile (Tom, 2026-10-11): (caster level + 1) / 2 missiles of
  1d4 + 1, always hitting - the AD&D rule, every game (Pool's code was read
  as level / 2; not followed). All on one target as the originals (Tom,
  2026-10-11: keep it; separate targets maybe later, as an option).
- Settings help (Tom, v0.84.0): every switch on the Settings screen has
  a circled "?" at its right (`ui::key_help`) opening
  what it does (`comfort_help_text`; Game Font's shows each font); a new
  switch needs its help text too. Key renamed: "Tap to Stop Demo".
- Engine comforts (Tom, 2026-10-10): anything the original games didn't do,
  added for the small screens, goes behind a switch in
  `src/app/features.h` (documented there and in SPEC section 11) so forks
  for bigger screens can turn it off. First: `CYD_BIG_ICON_PREVIEW`, the
  icon editor's big preview (480x320 always; 320x240 via Settings ->
  Large Icon).
  `CYD_ICON_GALLERY` (Tom, 2026-10-11, v0.71.0): the icon editor opens on
  a gallery of ready-made icons / heads / weapons / colour schemes (the
  player's own parts; the combinations are `engine/icon_looks.*`, ours);
  Edit = the original editor (its Exit returns to the gallery), Done =
  "Is this icon ok?". v0.71.1 (Tom): icons at twice their size, 4 x 3 a
  page, Prev / Next boxes beside them.
- Journal book memory (v0.52.0): while the book is open the game canvas
  waits on the card (`frame::park` / `unpark`, `_CYD/CANVAS.TMP`); a
  memory failure must never be reported as "no scanned picture".
- Card scan (Tom, 2026-10-09): scan ONCE; boot reads the scan log and
  loads the library from it. Rescan Card is the only rescan - never
  check the card for changes on its own. Everything the board makes from
  the player's files goes in `/GOLDBOX/_CYD/` (per game a sub-folder):
  the scan log (also readable text: games, PDFs, icons found, problems),
  icons decoded once at the screen's size, the journal entries.
  **The library's pictures (icons, box art) are made by the scan and
  saved; the library page only draws those files - never decoding or
  resizing on the fly** (Tom, 2026-10-16). A start whose card lacks this
  screen's pictures (scanned by an older version, or in a board of
  another size) runs the scan's picture step for the missing ones first
  ("Preparing Pictures", lines added to SCAN.TXT; `make_missing_pictures`,
  `picture_ready`); a page without its file shows the name without it.
  The scan shows a scrolling list of what it does ("Searching for Gold Box
  games...", "Found Curse of the Azure Bonds", "Processing Pools of
  Darkness Adventurer's Journal...") - it can take minutes.

## Bring your own game - hard rules
- The repo and firmware contain nothing from the games: no DAX files, no
  extracted pictures, text, journal entries or code. Tests build their own
  synthetic files. Screenshots of real game graphics stay out of the repo.
- Game files are read from `/GOLDBOX/<folder>/` on the SD card, never copied
  into flash.
- Tom's GOG game files are in this Claude Project's files: one zip per game
  (game files + GOG's goggame-* files incl. the icon .ico/.dll, no PDFs -
  2026-10-07) plus each journal as
  "<SHORT> - ... Journal.pdf". Fetch zips with the Projects tool
  (`project_read` -> local file), unzip to the session's scratch space (e.g.
  /tmp/claude-0/games/<game>), check with `tools/dax_tool/dax_inspect`.
  project_read refuses files over ~20 MB, and gives only the TEXT of a PDF
  (Curse's comes back empty) - making a journal table needs the PDF's page
  images, so journals must be uploaded inside zips to get their bytes.
- Tom may attach his own game files to a session for testing. Keep them in
  the session's scratch space only (never under the repo; .gitignore blocks
  *.DAX / *.pdf as a backstop), use them to check decoders, and never
  commit their bytes, pictures or text - tests stay synthetic.

## Licensing
MIT. Only copy code from MIT/BSD/Apache/zlib/public-domain sources and keep
their headers; update `THIRD_PARTY_NOTICES.md` when anything is brought in.
- **coab** (C# Curse of the Azure Bonds reimplementation, Simeon Pilgrim) has
  NO license: reading it to learn formats and rules is fine, copying or
  translating its code is not. Write our own code from the facts.
- GPL projects are reference only.

## Architecture
- One PlatformIO env per board, each sets exactly one `CYD_BOARD_*` flag;
  `src/boards/board_select.h` is the only file that tests them. Env options
  `custom_firmware_name` (`TTB-CYD-GBGE_<size>in_<DRIVER>_<touch>`, plus
  `_ESP32-S3` / `_ESP32-C5` for the newer chips),
  `custom_board_title`, `custom_board_hint`, `custom_board_tested`,
  `custom_chip_family` (the flasher's chip, ESP32 when not given) drive CI,
  releases and the flasher - platformio.ini is the single source of truth.
- Newer chips (v0.88.0): the card by SD/MMC 4-bit (S3) or on the display's
  SPI bus (C5, Arduino's `SPI`); sound by I2S to the S3's ES8311 codec
  (`hal/es8311.*`, set up over the touch's I2C through LovyanGFX's i2c)
  or I2S PDM on the C5's GPIO 26 - `hal/audio.cpp` has the three outputs
  (BOARD_AUDIO_DAC / _ES8311 / _PDM). PSRAM: Arduino's malloc puts blocks
  over 4 KB there by itself; the memory figures then include it. The
  display object is made in setup() (the S3 panics on floating point in
  static constructors). The C5's card shares the display's SPI bus: never
  read the card inside a startWrite / endWrite - drawing that reads the
  card as it goes uses `ui::card_draw_begin / card_draw_end` (Tom's C5s
  hung at Home's first icon, v0.94.1). Their serial log is on native USB (CDC on boot).
  S3 rules (v0.103.1, Tom's S3 crashed at Play): the codec is set up
  from the main task only (`audio.cpp` codec_setup - its I2C is the
  touch's, and LovyanGFX's i2c isn't safe from two tasks; the sound
  task never touches I2C; I2S boards' sound task has 5 KB of stack);
  the card's SD/MMC DMA never gets a PSRAM buffer - `plat::File` reads /
  writes into PSRAM go through a 2 KB internal bounce
  (`platform_esp32.cpp`), the engine's own fs::File reads use internal
  buffers (`heap_caps_malloc(..., MALLOC_CAP_INTERNAL)`).
  S3 touch (v0.103.4, Tom: heavy taps needed, inaccurate): the FT6336 is
  polled over I2C every time (`pin_int = -1` - with INT given, LovyanGFX
  reports no touch whenever INT isn't low at that moment) and reset by
  main.cpp as the maker does (`BOARD_PIN_TOUCH_RST`: 10 ms low, then
  ~300 ms to start - LovyanGFX's own reset is 1 ms). v0.103.5 (Tom:
  "improved, but still pretty bad"): a capacitive panel is read by a
  task of its own every 10 ms (ui.cpp `cap::sampler`, core 0) that
  queues Down / Move / Up - the loop only looked between its work, so
  quick light taps came and went unseen - and poll_tap plays the queue
  (press point, drags) as before; the I2C it shares with the codec is
  guarded by `hal/i2c_lock.*` (codec set-up, touch calibration hold it).
  Recalibrate Touch is on every board's Settings now; a capacitive
  board uses a calibration only when the player made one. v0.103.6
  (Tom: "delayed"): the FT6336 kept in its active mode (register 0x86 =
  0, written by the touch task until it takes) - by itself it drops to a
  25-scans-a-second monitor mode, I2C closed, after a moment untouched.
  S3 sound (v0.103.6, Tom: the step sound silent, Hit cut short, Pool
  seemingly silent): the FM8002E amplifier takes 100 ms to wake (its
  datasheet), so the codec's output, its clocks and the amplifier stay
  on from the first sound (`kKeep`; `audio_prepare()` at Play's start
  wakes them before the first sound; the I2S sends silence by itself).
  The ESP32-32E boards (3.2" / 3.5" / 4.0", amplifier enable GPIO 4) the
  same (v0.104.1, Tom's 3.5": Step and Hit "a microsecond", the long
  sounds fine): their amplifier also takes ~100 ms to wake, so it is
  switched on by `audio_prepare()` at Play's start and stays on (the DAC
  pin held at 0 V between sounds, not floating); only the DAC and the
  sound task come and go with the sounds.
  The display's set-up matches the maker's (TFT_eSPI's ST7796 sequence:
  same gamma, VCOM, power) - for colour questions look elsewhere.
- **Crash lines** (v0.103.1): a panic leaves a core dump in the flash's
  coredump partition; the next boot puts its summary in the Restarts log
  (`hal/crashinfo.*`: task, PC, cause, backtrace - RISC-V: ra, sp and
  the stack's code addresses) and erases it. Decode with the CI artifact
  `elf-<env>` of that build (the version line's hash) and
  `xtensa-esp32s3-elf-addr2line -pfiaC -e <elf> <addresses>` (the
  toolchain's xtensa-esp32- / riscv32-esp- for the other chips).
- `custom_board_tested = no` on a board until Tom has run THIS firmware on
  it. Tested: the five classic boards (Tom, 2026-10-09, v0.20.0); the 2.8"
  ST7789 resistive C5 (Tom, 2026-10-12, v0.94.1: both of his - the yellow
  and the "colorful" one - Home, scan and a Secret Play Test); the 4.0"
  ST7796 capacitive S3 (Tom, 2026-10-16, v0.103.3: Pool, Curse, Secret
  play); the 5.0" 800x480 IPS capacitive S3 (`cyd50s3_cap`; Tom,
  2026-10-31, the Hosyond board - Rotate 180 is its default,
  `BOARD_FLIPPED_DEFAULT`, so the USB port is the right way); a new
  board starts at `no`.
- **5.0" 800x480 S3 board** (FNK0115Q; `src/boards/esp32s3_50_rgb.hpp`,
  SPEC 5d): an RGB parallel panel; the engine sees **320x240** - the
  board's `Panel_Double` (a LovyanGFX frame-buffer panel in PSRAM) copies
  each draw's changed rectangle 2x2 into the panel's 800x480 buffer,
  centred with black bars (Tom's layout), at endWrite; never draw to the
  panel any other way. GT911 polled without INT (INT 18 = the NS4168's
  LRCLK), reset with the start-up sync (INT low) except while music
  plays - then RST only, INT never driven, the I2S closed while it switches
  (v0.210.6, `lrck_switch`: the synced chip drives INT and the music was
  static; RST only made taps less sensitive); touches in the bars
  dropped. Its settings, display fixes and touch calibration live on the card
  (`/GOLDBOX/_CYD/*.bin`, `BOARD_STORAGE_ON_CARD`, hal/storage's storage_open): a
  write to the internal flash cuts the PSRAM off and the panel's picture jumps
  (v0.213.3, Tom) - never write the flash while it shows. Serial on UART0 (CH340C: `ARDUINO_USB_CDC_ON_BOOT=0`). Sound
  `BOARD_AUDIO_I2S` (no codec, clocks kept on as the S3 codec's). The SD
  card on SPI (FSPI, `BOARD_SD_SPI_PORT` - no VSPI on the S3). QEMU:
  `qemus3_50` (`run_qemu.py --s3 --env qemus3_50`) checks every 2x copy.
- 2.8" ESP32-2432S028: touch is bit-banged (`touch_xpt2046_soft.hpp`, an
  `lgfx::ITouch`) so the SD card can have VSPI. Keep it that way - the engine
  needs the card.
- Landscape (rotation 1; Rotate 180 = 3). Layout always from the panel size.
- No LVGL: the games draw their own screens. `src/engine/` is plain C++ (no
  Arduino), host-tested in `tools/host_tests/`. `src/ui/frame.*` holds the one
  320x200 canvas (palette indexes) and presents it 1:1 or 1.5x (480x320).
  Since v0.87.0 the canvas is **4 bits a pixel** (32,000 bytes; Tom
  2026-10-12 "focus on memory": EGA's 16 colours) - pixels only through
  `pic::Canvas::get / set / get_row / put_row / fill` (never `px[...]`);
  `frame::set_depth(8)` only for the Resource Test's 256-colour VGA
  pictures (back to 4 on any other screen). The playsim runs 4-bit too
  (CANVAS8=1: a byte a pixel - its snapshots must be identical).
  **The VGA games need the 8-bit canvas back** (Tom, 2026-10-12): Pools of
  Darkness (checked: its GOG PIC / BIGPIC / CPIC blocks are 256-colour
  VGA pictures, 479 of them), The Dark Queen of Krynn, Unlimited
  Adventures (Treasures of the Savage Frontier: check its files when we
  get there). The depth will be the game profile's choice
  (`frame::set_depth` already does it); for those games the memory
  budget is 32 KB tighter - plan their memory with that.
  `src/ui/ui.*` = keys, header, touch filter for the engine's own screens.
- Facts that live in a game's program (START.EXE / GAME.EXE, EXEPACK-packed;
  e.g. the screen frame's tile tables) are read from the player's copy at
  run time (`engine/exepack.*` unpacks just the bytes asked for; Play
  reads them from the unpacked copy `_CYD/<folder>/PROGRAM.BIN` the scan
  / Play's start make - `play::prepare_program`, Tom 2026-10-24: slow
  starts), found via a
  per-release entry in `engine/profile.*` (file size + unpacked size, data
  segment base, table addresses). Never copy those tables into the repo.
- Game folders (Tom, 2026-10-09): the GOG install folders copied as they
  are - `/GOLDBOX/Curse of the Azure Bonds` etc. Docs, screens and examples
  use those names, not short DOS names (the scanner still recognises short
  names like CURSE: `engine/games.*`). Dark Queen / Unlimited Adventures are
  .TLB/.GLB "newer format" games, listed, not readable. The Steam / SNEG
  releases (Tom, 2026-10-10) are found too: each game's SNEG folder copied
  into /GOLDBOX as it is (`CURSE`, `POOLRAD`, `SECRET`, `Pools of Darkness`
  ...), the DAX files two down (`<folder>/GAME/<SHORT>`), the journal in
  `<folder>/Documentation/`, the icon `game.ico`; folder listings in the
  Project ("Steam SNEG Directory Listing*.txt"). Their .CFG save path
  includes the game folder's own name (`C:\CURSE\SAVE\` = `GAME/CURSE/SAVE`;
  `savegame::drop_own_folder`, v0.71.1).
- Chooser (Tom, 2026-10-10, v0.53.0): a game's page is four big keys -
  Resource Test (the DAX file / block viewer, behind it now), Screen Test,
  Walk Test, Play Test. The Play Test starts with the title sequence and
  the version line's Play / Demo, then the party menu (as the games do).
  v0.72.0 (Tom, 2026-10-11): the page is **Play** + **Settings** only;
  Settings = the engine comforts' on/off switches + Game Sound, one set
  for ALL games (settings.h `comforts_off`; per-game only if a need shows
  up), As Original / All On, and **Dev Tools** at the bottom (the three
  tests). New comforts get a features.h switch AND a Settings key.
  **One Settings screen everywhere** (Tom, 2026-10-12, v0.91.0: "the
  chooser's settings and the game settings ... should be the same (except
  the game specific settings)"): Home, a game's page and the in-game Game
  menu's **Settings** tab (was Options) show the same keys - the board's
  (Brightness, Volume, Game Sound, Invert, Swap Red/Blue, Rotate 180,
  Recalibrate Touch, Asset Viewer 1.5x on 480x320 outside the game,
  Logs, the version / board / memory lines) then the comforts; a game's
  own keys (Game Fixes, for a game with fixes) only with a game in hand;
  bottom: As Original, + Dev Tools (game page) or Back to Game (in game);
  2 x 4 a page, arrows bottom right (viewer.cpp `set_entries`, SetFrom).
- **The menus** (Tom, 2026-11-17, his tree; v0.209.0 - replaces the Game
  menu's tabs, the game's page and its Settings / Dev Tools): the Game key
  and Home's Settings open the same pages (viewer.cpp `Page`, `page_items`),
  up to 8 keys a page (2 x 4), Back bottom-left (the game's top page: Back to
  Game), page arrows bottom-right. In a game: Display, Audio, Game Play,
  Journal, Cheats, Quick Actions, System, Exit Game (one tap); at Home the
  same less the game-only ones (Journal, Quick Actions, Exit Game; Cheats
  shows only Max Hit Points). Display: Brightness, Right Handed / Left
  Handed, Rotate 180, Invert Colors, Swap Red/Blue, Recalibrate Touch,
  Enhanced Map/Party Display Strip (5.0"). Audio: the old Sounds page (Game Sound, AdLib
  Music, Volume, the effects to hear - in a game). Game Play: Original Games
  (on: every Enhancement / 1E Rule / Game Fix / Max Hit Points off, the
  player's set kept and given back when it goes off; any switch can still be
  turned on meanwhile; the Cheats page is never hidden), Enhancements, AD&D
  1E Rules, Game Fixes (in a game Every Game + that game's page; at Home every
  game's - a fix shared by games shows on each of their pages). Journal: the
  entries + Whole Journal (the book). Quick Actions: On / Off at the top.
  System: Rescan Card, Clean Up Game Files (Tom, 2026-11-24: what the
  engine never reads taken out of the game folders, the PDFs, saves and game
  files kept - `game/tidy.*`, its rules in tidy.h; a new file the engine
  reads must not match them - tools/devkit/tidy_check.sh), Device Info
  (version, board, memory, each game's
  release - Steam / GOG / unknown), Card Log, Restart Log, Error Log, Memory
  Log, Send Logs. Home: a tap on the game starts it (no game page; Rescan
  only in System, or a tap on an empty card's page). Gone (Tom): Cheats Tab,
  Asset Viewer 1.5x, Dev Tools, Menu Highlight / Readable Messages /
  Journal Pop-Up / Tap to Stop Demo switches (always on). The settings file
  is SET2 (64 bytes; SET1 files read into its start, their Game Fixes off =
  every fix off). New switches: a page entry, a name, help ("?").
- **Scroll Bundles is for all games** (Tom, 2026-11-29): the Dark Queen too - its saves hold a bundle as
  plain scrolls (its own loader drops type 0x49 bundles) and `_CYD/<folder>/QBUNDLEx.TXT` the groups (SPEC 11).
- **AD&D 1E Rules vs Game Fixes** (Tom, 2026-11-17): a rule of the 1st
  edition books the originals left out is an AD&D 1E Rule (`rules::adnd`,
  `Adnd` bits, `rules::adnd_info` - name, games, help): Magic Missile,
  Multi-Class Hit Points, Thrown Weapons, Magic Items (PoolRad's Flame
  Tongue only), Age with Time, Power Word Kill, Protection from Evil,
  Raising the Dead (Tom, 2026-11-27: free, always works - PHB p.12's
  Constitution point, limit and survival roll left out on purpose). An
  addition of ours the engine applies is an Enhancement (`rules::enh`,
  `Enh` bits; Tom, 2026-11-17): Coin Exchange, Flasks of Oil (oil is no
  magic item), Thrown Strength (Tom, 2026-11-27: Strength's damage on a
  thrown weapon - the 1E Thrown Weapons rule is Dexterity only, DMG p.64). A
  mistake in an original's code is a Game Fix, each its own switch
  (`rules::fix(rules::kFix...)`, `rules::fix_info` - name, the games it
  touches, help). Engine code never asks "the fixes" as one: a new fix gets
  its own `Fix` (and table row), a new 1E rule its own bit. Tests: 
  `rules::set_all(bool)` (all fixes and rules) / `rules::all_fixes()`.
  **The fixes are a `rules::FixSet`** (two 64-bit words - v0.276.0 passed 64 fixes): `set_fixes_off(FixSet)`,
  `fixes_off()`, `with_fix(set, k, on)`; a plain 64-bit mask converts (the first 64). Boards: fixes_off's 8 bytes
  and fixes_off2's 2 in the settings record (`settings_fixes_off` / `settings_set_fixes_off`); PM's settings.cfg
  `fixes_off` / `fixes_off2`. Original Games turns every one off - a fix newer than a settings file too.
  **"As Original" goes back only to what we deliberately copied** (Tom, 2026-12-14: "let's not write code to break
  things we already deliberately fixed. I'm not a purist for the original if the original was broken"): an
  original's mistake the engine never had gets no switch.
- **A mistake found in one game is looked for in all nine** (Tom, 2026-12-15: "There's no point in fixing one game
  only to have the same problems in the others"): the same code path, table or rule checked in each game - by its
  program where we have it, by the engine's path for that game, and in play - and the fix's games mask set from
  what was found, never from the game it was first seen in. The report names each game and what was found there.
- **A fix is tested by its effect in the game, every place the game reaches it** (Tom, 2026-12-15; the PM repo's
  rule of 2026-11-18): a host check of the engine's function is not "tested in the game". Each new switch: its
  effect seen on and off in play (the playsim on the game's files, or the port's switch_test.py), and every screen
  that reaches the same rule - a race's adjustments at creation, Modify Character, the Character Editor, Add
  Character's import - not only the first. Say plainly which were seen and which were not.
- **Race Adjustments and the race limits** (Tom, 2026-12-15): the adjustments change the dice's rolls at creation
  only; the stat is then held to the game's race limits table (every game's: the 1st edition Player's Handbook's -
  elf Dex 7 - 19 / Con 6 - 18, halfling Dex 8 - 18 / Con 10 - 19, dwarf Con 12 - 19 / Cha 3 - 16): a halfling's
  rolled 18 Dex +1 is 19, held to 18 - and the same at the low end: a roll pushed under the race's minimum is raised
  to it. Modify Character and the Character Editor keep the same table.
- **Mirror Image** (Tom, 2026-12-16): any hit, strike or spell effect that hits an image uses that image up - an
  item's power too (the Dark Queen's original spares the images then: not copied). **An area spell (a Fireball)
  strikes every image at once: all of them gone, and the caster still harmed** - the Game Fix Area Spells Hit
  Images (the originals' images only meet spells at picked creatures).
- **Magic resistance, each target on its own** (Tom, 2026-12-16 13:46): when a spell is cast, every creature it
  affects is evaluated individually - has it magic resistance? roll for it and act on the result; then the saving
  throw and any other resistances adjust the damage. Nothing carried from an earlier spell decides it (the
  originals' left-over affect byte is not copied, no switch).
- **Fire Shield's zap** (Tom, 2026-12-16): it is the spell's damage, so the attacker's magic resistance applies, at
  the shield's caster's level (the zap effect's byte keeps it).
- **poolrad-decomp** (github.com/episcopus/poolrad-decomp; Tom, 2026-12-14): a reference only - its licence covers
  the project's tools and C host; the decompiled program (`src/`, `c/game/`) is SSI's: read it, never copy its
  code or tables into any of our repos.
- Clear font (Tom, 2026-10-11, v0.73.0): the engine's OWN 8x8 font
  (`tools/fonts/clear8.txt` -> `make_font.py` -> `engine/font_clear.cpp`),
  bold upright capitals + real lower case, a comfort (`CYD_CLEAR_FONT`,
  Settings key) - OFF by default (Tom: the original font stays the
  default), switchable mid-game from the Game menu's Settings tab (the
  text on screen changes with it). Third-party fonts (the Gold Box Companion's
  have no license and are the game's own glyphs retouched) are only looked
  at, never copied; edit the .txt art and regenerate. v0.74.0 (Tom): the
  key is **Game Font** - Original / Clear / Darkness (the player's own
  Pools of Darkness 8X8D0.DAX, only when that game is on the card);
  v0.84.0 (Tom) adds **Clear Caps** (Clear's capitals, no lower case).
- Game Fixes (Tom, 2026-10-12, v0.90.0; `CYD_ITEM_FIXES`; named Item
  Fixes until v0.139.0 - Tom, 2026-10-23: keep the originals' behaviour in
  the game, every fix of theirs behind this switch): items the
  originals got wrong made as AD&D describes them, behind a switch (on by
  default) - Pool's Flame Tongue becomes Curse's / AD&D's sword
  (`items::fix_item`, the facts in `profile.items.flame`); the save files
  always keep the original's bytes. A new fix of an original mistake goes
  here too (Tom wants the originals' behaviour available).
  The Settings switches page past 8 (arrows bottom right).
- Icon Portrait (Tom, v0.84.0; `CYD_ICON_PORTRAIT`): View Character shows
  the combat icon x3 in a game-tile frame where Pool draws portraits
  (Curse: the 3D view's frame tiles, cols 26-38 rows 1-13); where the game
  has a portrait (Pool) it comes first, a tap swaps; Pool's own portrait
  on View is the original's (from the party menu).
- Enhanced Map/Party Display Views (Tom, 2026-11-01; `CYD_COMPANION_VIEWS`, Settings key,
  `comforts_off2`; SPEC 4 / 11): 480x320 - a tap on the Enhanced Map/Party Display panel
  cycles Map -> Party -> Battle (fights only; a fight starts on Battle,
  the player's view comes back after). 320x240 / 5.0" - the Map key in a
  fight shows Battle over the game screen (the fight's key row has Map
  before Game). Drawing in `game/companion.*` through a Painter (board:
  viewer.cpp LgfxPainter; playsim COMPANION=1 writes *_party / _battle /
  _page.ppm beside each snapshot); data via `play::panel_*` - no memory
  kept, nothing drawn inside a fight's work. Monsters' records go before
  a fight's results: panel_dot skips them once `ml` is gone.
  The map on an overland (Tom, 2026-11-22; SPEC 4): its travel-ability - a wall wherever a step is refused, the
  arrow at the party's square, the places the scripts know (orange) - PoolRad's wilderness first (v0.213.0:
  `play::map()` / `map_place`, `overland::step_refused`, `ecl::find_places`), the marker overlands next after Tom
  has tried it; zoom / panning if it's too small. Never the last 3D map there.
  Party view's classes (Tom, 2026-11-14): a class with the experience for
  its next level magenta (Tom, 2026-11-20: as the games' party list - was yellow; the member's name
  magenta too unless it is the chosen one, white) - its name and level only ("Fighter 2/Magic-User
  1/Thief 2": only "Magic-User 1"; short "M1"), `PanelMember::ready`
  (`create::ready_classes`; play.cpp `ready_bits`, cached per member).
  The party card (Tom, 2026-11-30, from mockups): name / HP, then classes / state, then the HP bar and
  an XP bar together at the foot (`PanelMember::xp_pct`: the class nearest its next level; magenta when
  ready; none past every last level) - the bars part one member from the next. Not the bars apart.
- Show Rolls (Tom, 2026-10-31; `CYD_COMBAT_ROLLS`, on by default): fight
  pages show their rolls at the panel's foot (rows 19-21, never over the
  message) - "To Hit: d20+mods=total" / "Needed: N" (counted from THAC0
  20), "Damage: dice+mods=done", spells' saves and damage as rolled. The
  engine writes rolls down only via `combat::g_rolls` (log_roll in
  attack / saving_throw / harm); new dice that a page tells of go
  through log_roll, and play stays identical with the switch on or off.
- **Character Editor** (Tom, 2026-11-29; `CYD_CHAR_EDITOR`, SPEC 11): the Cheats page's key, where the other
  cheats open, "Save your game first" on it. Game limits by default (each game's own: Modify's bounds, its last
  level), a switch for "No Limits" - what the games' tables cover, a buffer under each storage (Tom, 2026-11-30: stats
  3-25, levels to the last, experience 2,000,000,000, age ten years under the race's greatest, hit points 225, coins 60,000 - room
  for Aid's points or a hoard, so nothing wraps). NO race or class changes.
  The engine does it all (`play::edit_*`, play_edit.inc); the boards' page is viewer.cpp's; the PortMaster and
  Android repos build theirs on the same calls (Tom: their own chats) - docs/character_editor.md is their brief,
  keep it up to date with any change to the calls. Check: tools/devkit/edit_all.sh + a DOSBox load of the saves.
  Its item catalogue is made by the card scan (`play::prepare_game`, Tom OK'd the call) - never on demand.
- **Books recognised by their contents** (Tom, 2026-12-05 12:54, OK'd from the PortMaster session - a player's GOG
  Gateway cluebook "not a known edition"): a known journal scan or cluebook whose file differs (pages added or
  missing, re-saved - a new /ID or size) is recognised by its pages - each page's picture size against the edition's
  (the tables' `dims`: sizes only, made by the table tools from Tom's copies), the pages lined up, then checked (a
  cluebook's walls on its grid lines, a journal piece's ink) - and accepted only when that checks out, never guessed.
  What was tried and why it failed goes to the scan's log (`cluebook::Sink::note`, `journal::why`).
- **Nothing made or changed on demand** (Tom, 2026-11-29, for the engine and every front end: "a process-once"
  engine - the game files never change): anything made from a game's files, or a change to the player's
  folders the engine needs (GOG Secret's SAVE folder and the saves moved into it), is done by the card scan -
  `play::prepare_game` beside `prepare_program`; a card scanned by an older version gets it in the boot's
  "Preparing" step (`game_files_ready`), never at Play's start or a feature's first use. A new kind of
  made file goes into prepare_game (or a scan step of its own) in the same version.
- Camp Fix and Cheats (Tom, 2026-11-01; SPEC 11): `CYD_CAMP_FIX` -
  Pool's camp gets Curse's Fix (the only game lacking it); `CYD_CHEATS` -
  the Game menu's Cheats tab: Healer (the game's temple, free), Merchant
  (all its shops' goods - `ecl::find_shops` / the SHOP n lists - at the
  lowest price factor its shops set), Sanctuary (its camp, rests never
  interrupted); only at the exploring menu or a script's menu-only place (Curse's
  travel menu and menu towns - Tom, 2026-11-16; `play::cheats_ready`), the
  screen parked in `_CYD/CHEAT.TMP`. Settings keys Camp Fix / Cheats Tab
  (`comforts_off2`). A "Game Enhancements" list: Tom's open question
  (TODO). Tom, 2026-11-06: Cheats' **Trainer** - the game's own training
  hall (its party menu, `cheat_trainer`): every class (0x7EA8 = 0xFF while
  open, restored on leaving and in its saves), free (`train_free`),
  otherwise the game's training; Modify Character for anyone there
  (`can_modify` skipped, the game's bounds kept); Begin goes back.
  **Disable Race Level Limits** (Tom, 2026-11-21, from the PortMaster session; `CYD_NO_RACE_LIMITS`,
  `Settings::no_race_limits`, `Options::no_race_limits`, OFF by default; the Cheats page's "No Race Limits"
  key): no race stops a class's levels (`create::set_race_limits` - training, a new character's starting
  levels, the "may train" colour, Restoration's own limits - v0.264.4); each game's own last level of a class and the Dark Queen's knightly orders
  stay. Not in Original Games (off there, the player's choice kept).
  **Max Hit Points** (`CYD_MAX_HP`, `Settings::max_hp`, OFF by default):
  a Settings key and the same switch on the Cheats tab; training's hit
  dice at their highest (`create::Dice::max`), the rest of the game's sum
  unchanged; level-ups and (Tom, 2026-11-06) a new character's dice too.
  **Auto-Identify** and **Weak Enemies** (Tom, 2026-11-30, from the Gold Box Companion's list;
  `CYD_AUTO_IDENTIFY` / `CYD_WEAK_ENEMIES`, `Settings::auto_identify` / `weak_enemies`, `Options::`, OFF by
  default, off under Original Games): an item coming into a member's inventory identified (`rules::add_item` /
  `pile_onto`); every foe of a fight - and any that joins it - at 1 hit point of 1 (play_fight.inc
  `weaken_foe`; experience and treasure the game's). The Cheats page: the game's screens + the Character Editor
  on its first screen, the switches (Max Hit Points, No Race Limits, Auto-Identify, Weak Enemies) on a second,
  page arrows bottom right; at Home the switches alone. Checks: `behave features` K10 / K11.
  **Stacked AC Bonuses** (Tom, 2026-11-30: "all armor, shield, and ring of protection ... would add together, none
  overlapping"; `CYD_STACKED_AC`, `Settings::stacked_ac`, `Options::stacked_ac`, OFF by default, off under Original
  Games; the fifth switch on the Cheats page's second screen): `rules::recalc` keeps a ring's / cloak's / slot 5's
  plus over magic armour and adds every ring's (the originals and DMG p.130: none over magic armour, the better
  ring only). Armour against bracers stays the better (both are base AC); no game has an amulet of protection.
  Check: `behave features` K12 (PREPARE=1 - it uses the editor's catalogue).
- **Paladins & Rangers in PoolRad** (Tom, 2026-12-06: "an Enhancement ... a toggle under the Enhancements for
  PoolRad. When toggled on, it should present a message saying that their saves will likely NOT be compatible with
  the original games and the characters might not import into Curse"; "off by default"): `CYD_POOL_CLASSES`,
  `rules::kEnhPoolClasses` (NOT in `kEnhAll`), `Options::pool_classes`, `Settings::pool_classes`; the Enhancements
  page's "Paladins & Rangers" key, whose turning on shows that message (viewer.cpp `pool_warn`; the port's
  show_notice). What it does and where: SPEC 11. Reuse the other games' paladin / ranger code - never a second
  implementation; PoolRad's own tables are changed only in the loaded copy (`classes::Tables::pool_extra`).
  Check: `behave pool` ONLY=palrang.
- Auto Join (Tom, 2026-11-16; `CYD_AUTO_JOIN`, Settings key, `comforts_off2`
  bit 32, on by default; SPEC 11): an item taken from a treasure joins a pile
  of the same its taker carries (Join's own test), needing no slot.
- Save Slot Info (Tom, 2026-11-17; `CYD_SAVE_INFO`, Settings key, `comforts_off2`
  bit 64, on by default; SPEC 11): Save Which's empty slots grey, used ones
  white; while Save / Load Which asks, the game screen is the highlighted
  slot's save - its words left (time where the platform has a clock -
  `plat::file_time`, a weak stand-in on the boards; the place from
  `engine/places.*`, our own block -> name table, Tom OK'd; square, clock,
  "N party members"), Companion-style cards with icons right - **always, a
  panel beside the game or not**. **The Enhanced Map/Party Display keeps the party in play and
  its map** (Tom, 2026-12-12: "The current party's display should continue to display the
  current party, and the map should display the current location. But the right half of the
  game display should display the save/load game slot's party" - v0.275.3; 0.200.x - 0.275.2
  gave a side panel the save's party and, from 0.208.0, its map). `play::set_side_panel` does
  nothing now.
- Quick Actions (Tom, 2026-11-09; `CYD_QUICK_ACTIONS`, Settings key,
  `comforts_off2` bit 8, on by default; SPEC 11): the Game menu's Quick
  tab - an ENGINE page (Tom: "the game/settings menu of the engine ...
  smaller fonts ... more descriptive ... the whole screen"; never on the
  game canvas): the whole party down the left (NPCs marked), the chosen
  one's 8 switches as keys with boxes and full words (Melee, Missile,
  Spells, Items, Bandage First, Move, Turn Undead, Guard), a strip saying
  what the last tapped does, Back to Game + "?"; viewer.cpp draws, the
  logic is play::quick_begin / quick_toggle ... (play_quick.inc); kept BY
  NAME in `_CYD/QUICK.TXT`. NPCs (Tom, 2026-11-09): their own switches,
  starting at kComputer (all but Bandage First, Spells ticked = the
  originals' AI); monsters always the game's.
  Defaults: all ticked but Bandage First (Tom: unticked = the game's own
  bandage order; ticked = at the turn's start) and Spells - the
  original's Quick. Spells = the originals' Magic On (Alt-M in a fight,
  off at every fight's start; checked in DOSBox and each game's AI gate,
  2026-11-09): ticked, Quick casts that character's memorized spells.
  The column is "Move" (Tom), never "Advance". Missile ticked (Tom,
  2026-11-11): the player's own Quick characters ready their best loaded
  bow / crossbow / sling whenever no foe is next to them, at every step,
  when it can hurt a foe in sight (the turn's target or another - then
  only such foes are shot; v0.196.13) (`Fighter::qa_shoot`, choose_weapon;
  fight_check R19). Archers so differ from the originals by design
  (qa_verify's defaults-vs-off DIFFERENT there). The weapon by its
  expected damage a round (Tom, 2026-11-25: attacks, to-hit against the
  foe's AC, Strength / Dexterity / pluses by the game's recalculation on a
  copy, range, ammunition - `combat::quick_weapon`, `Fighter::qa_own`,
  play_fight.inc `quick_fig`; SPEC 11); flasks of oil are an ITEM to Quick
  Actions (Items, not Missile - Tom); holy water only at foes it hurts
  (PoolRad's / Gateway's undead); after a Quick fight a member Quick
  switched to a missile weapon readies its weapon and shield again
  (`qa_restore` - Tom, 2026-11-26: its AC). Engine: `Fighter::qa`,
  `think` / `choose_weapon`, `ai_step`, `play_quick.inc`.
- The computer's step (round 15, 2026-11-10, from the originals' code):
  every DAX game steps by its mood rows (combat::Tables mood / flee_inc /
  step_pool / clouds, read from the program; the AI dice once a turn), a
  run's way from the party's facing; tools/devkit/oracles/aistep.py reads
  each GAME.OVR's try / step, rules4 aimood checks it. Feeblemind by each
  game's handler (rules4 feeble; Death Knights' drain-2 behind Game Fixes).
  Round 16: the step back's second finder skips the sight test in its
  second pass (`combat::finder_any`, Tables::finder_scan for Darkness-type).
  Round 17: that finder is also the AI's turn target in every DAX game (kept
  while seen, walls and reach aside; Tables::finder_first; oracles
  turnfind.py / onhit.py - on-hit needs damage per Facts::hit_needs_damage).
  Round 18: at moves 0 the computer guards (all nine), and its guard is
  the original's routine (`combat::guard_takes`: held, a missile weapon
  readied or no moves - no guard, the turn ends); the Dark Queen's own
  finder (`Tables::finder_queen`, DQK.EXE 0x28AFE); oracles/guard.py.
  Round 19: the Dark Queen steps by its mood rows too (DS 0x5DB4, 6 bytes
  a row - TableAt::mood_stride; oracles/qstep.py); every step routine's
  NPC test (Tables::step_npc, Battle::morale_fig) and magic-user rule
  (Tables::mage_rule: per game, Gateway keeps its distance, Secret's dual
  class), the morale 102 test only where the original has it
  (Tables::morale_cap); the Krynn Yells skip the held (oracles/yell.py).
- The computer's spells (round 20, from each original's code; facts the
  Project's claude/rules_round20_facts.md): profile::ai_cast (combat::
  AiCast) - the d7 games' judge `combat::ai_judge`, the by-priority games'
  (Darkness, Treasures, Death Knights, Queen) sorted chooser and per-spell
  use tests `combat::ai_use` (AiUse rows, checked against the originals'
  routines RUN in Unicorn: tools/devkit/oracles/emu16.py + aicast.py,
  python with unicorn in /tmp/claude-0/uvenv; rules4 aicast), targets by
  `ai_targets` / `finder_reach`; no target = "Spell Aborted" (spell lost,
  turn over).
- The Dark Queen's effect hooks (round 16): DQK.EXE's hook switch 0x7202
  calls the handlers at DS 0xBEE8 + 4 x effect (overlay w9: segment 0x2B3A
  at file 0x4DE90, 0x30CC after it) - Facts::q (`queen_roll_hooks`,
  `queen_ac`: the hooked roll under 0 misses; the target's AC as event
  0xB leaves it), its clock steps effects at each round's START
  (`q.tick_at_start`); oracles/qhooks.py, rules4 qhooks.
- The computer's bandaging (round 12, 2026-11-09, from the originals'
  code): in its move-and-attack step in every game (Curse GAME.OVR
  0xC7EC +0x3D ...), never at the turn's start; PoolRad's computer never
  bandages (SPEC 12; rules4 bandorder).
- Gold Box Companion files (Tom, 2026-10-11): its author's work - read
  from the player's copy on the card, NEVER shipped or copied into the
  repo (no license). Its combat icons: `/GOLDBOX/GBC/DAX-Icons-EGA`
  (the GOG Companion's GBC folder copied to /GOLDBOX/GBC) as more icon
  gallery pages, picks by name in `_CYD/<folder>/ICONS.TXT`
  (`engine/gbc_icons.*`). Its Resources docs (formats, item lists,
  monster manuals) may be read for facts, like coab.
- Library (Tom, 2026-10-07): title bar shows the firmware version (to see
  which build is flashed); ONE game a page, no key look, the whole space
  between header and bottom keys - its GOG icon as big as fits (scaled from
  the 256 px PNG: ~154 px on 320x240, ~194 px on 480x320), the title and
  info lines wrapped inside the space beside it; < > page through games;
  (v0.103.0: Rescan / Settings in the header, below); the scan shows its
  scrolling list (Card scan above). Icons come from the
  player's goggame-<id>.ico / .dll on the card (`engine/icon.*`), never from
  the repo.
  **Box art** (Tom, 2026-10-12, v0.102.0): the Steam / SNEG collection's
  `Launcher` folder copied into /GOLDBOX (beside the game folders; not
  listed as a game) has each game's box art in
  `Launcher/Sprites/Backgrounds/Back-NNN.jpg` (`games::box_art_file`, Tom's
  list). When it's there the library page shows it in place of the icon,
  filling the whole card (centred, the overflow cut off) with the game's
  name centred over it (outlined). Same rules as the icons: the scan makes
  it once at the page's size (`_CYD/<folder>/BOX<w>x<h>.BIN`, RGB565 rows),
  the page draws that file; a board of another size makes its own at
  the start (above) - never on the page. The JPEGs are 2016 px progressive: `engine/jpeg_thumb.*`
  reads them at 1/4 size from their first scans only (our own decoder),
  `jthumb::Fit` scales.
  **The page since v0.103.0** (Tom, 2026-10-12, from mockups): the art the
  full screen width, top-justified (`ART<w>x<h>.BIN`), under Home's own
  header - 36 px on 320x240 so the art (320 x 204) fills the rest, 40 on
  480x320 (the art's bottom cut) - with **Rescan** (was "Rescan Card")
  and **Settings** as small keys right-justified in it; no bottom keys.
  Invisible tap zones: left third = the game before, right third = the
  next one, ROUND (Pool's left goes to the last game, the last's right to
  the first), middle third = open the game. Faint hollow triangles at
  the sides as the clue (`hints_blend`: a 1 px cream line over a fainter
  dark one, blended into the art's rows) - not arrows, not keys; the
  attention goes to the art and the name. Icon pages (no box art) keep
  the icon + lines inside the same strips, triangles on black.
- Play Test (`src/game/play.*`, v0.8.0): the script machine is
  `engine/ecl_vm.*` (plain C++, host-tested with synthetic scripts); the
  front end only shows what it asks for (Wait: Print, Menu, ListMenu,
  Number, String, Pause) and answers. Things that need a party are logged
  and passed over until M5/M6 - never faked. Since v0.14.0 it opens at the
  games' party menu (`engine/party.*`, `engine/savegame.*`): Load Saved
  Game reads the player's saves (GOG ships `SAVE/SAVGAMA.DAT` with a sample
  party); since v0.20.0 Create New Character (`engine/create.*`,
  `engine/classes.*`: rule tables read from the program) and BEGIN needs a
  party, as in the games. While text or a one-choice
  menu waits, any key goes on (like "press a key"; movement keys and
  taps too - Tom, 2026-10-31, though the originals wait for Return).
  After a script moves the party the position line shows the new square
  at once (Tom, 2026-10-31; the originals show the old one until the
  next step). Also kept as ours (Tom, 2026-10-31): Quick lasts one fight
  (Pool's own keeps it for the next); typed fields (a script's question,
  "How much will you take?") show the cursor; the highlight is on every
  menu and list, also while a question asks about the item / coin line
  (the originals unlight the list) - never take it away to match.
  The game's questions (INPUT NUMBER / STRING) use an on-screen keyboard
  in the viewer (`play::input()` / `play::input_key()`); event pictures
  animate only while a menu waits (as in the games).
- Combat (v0.32.0): `engine/combat.*` (battlefield, placement, rounds,
  attacks, the computer's turns, experience; host-tested) and
  `src/game/play_fight.inc` (the fight's screen and menus, the treasure step -
  included by play.cpp inside its anonymous namespace, not compiled on its
  own). Facts from coab: the Project's claude/combat_setup_facts.md and
  claude/combat_rules_facts.md, claude/combat_fx_facts.md (pictures in
  flight, magic hits, the computer's weapon; v0.41.0),
  claude/monster_fx_facts.md (monster special abilities, `combat::MonFx`;
  v0.61.0), claude/curse_finish_facts.md (the game won, the bolt's path,
  coughing, Detect, stat items, file names, aim-5 picking; v0.65.0) - read
  them before changing combat. The
  playsim runs a fight with `RUNAT=<addr> FIGHT=1` (Quick for everyone;
  `FINDMON=1` lists the loaded script's LOAD MONSTER addresses - the GOG
  save A: 8AC2, 947B; `MONSWAP=area:id[:copies]` fights another monster
  there, e.g. 1:53 the black dragon, 4:40 the beholder; `FORCESPELL` /
  `FORCEWEAPON` / `FXSHOTS` to try spells, shots and their pictures).
- `tools/playsim/` (Claude's side, Linux): runs the Play Test on the PC
  against the game files in scratch space (the PC platform layer,
  `tools/host`); use it
  to check script behaviour and take canvas snapshots before pushing.
  Its card is like the board's: `/GOLDBOX/...` paths map to the game
  folder's parent, and `library::path_of` adds `/GOLDBOX` as on the board
  (v0.21.0: a doubled `/GOLDBOX` in the save paths went unseen before).
  Snapshots of real game screens stay in scratch, never in the repo.
  v0.85.0: the shim's card has the board's 4 file slots (a fifth open
  fails, "[fs] no file slot left" on stderr); LCD=1 snapshots show only
  the rows the game marked changed (what the board's screen gets);
  FIGHTCHECK, FIGHTOPS pad steps (>d, ., !x,y), TELE0, PEEK, DISASM.
  `tools/playsim/sweep.cpp` (v0.68.1) is the game test: modes spells,
  campspells, monsters, items, classes, events (every script block,
  every square), saveload (round trip) and monkey (random taps / keys /
  moves with invariant checks; MAREA / MBLOCK start it in a block). Build
  it with -fsanitize=address,undefined; give each run its own copy of the
  game folder (runs save over the slots). Mode `testchars` (2026-10-12,
  Tom: characters to test items with) writes ITEMTEST1, 2 ... (files
  ITEMTST<n>) with every magic item of the game, each with a class that
  may use it; Pool's save-only items come from a scratch file (EXTRA=),
  never from the repo; the characters go to Tom as a zip, never committed.
  **Rule tests** (2026-11-01, Tom: find rule bugs systematically, every
  game): with -DCYD_TEST_HOOKS the engine tells every fighter action to
  `combat::g_act_hook` (`CYD_TEST_ACT`; board builds have none) and
  `tools/playsim/fight_check.inc` checks the fight's rules R1-R12 on each
  action and tick (pump and the fuzzer; a break prints "!! RULE Rn" with
  the fuzz seed). `sweep <folder> fightfuzz <seed> <fights>` plays random
  fights (random monster from the game's MON*CHA / MONCHA.GLB, copies,
  party turns, statuses put on as turns begin, guards, the turned, the
  fallen); FUZZONE=k replays fight k alone, FCWATCH=i / FCACTLOG=n trace.
  `behave matrix` (-DBEHAVE_MATRIX) is the status x trigger matrix on a
  cleared field (own turn, guard, free attack, attacked, attacking, saves,
  moves, fleeing, experience, charm). Per-game env as the behave runs
  (GAME, BOOTSLOT, MAREA / MBLOCK, FIGHTAT, CACHE). Expected values from
  the rules / coab / the originals' code, never the engine's. Round 2:
  the matrix adds weapon immunities (+0-+3), Mirror Image / Displacement
  against blows and morale; `behave levels` (-DBEHAVE_LEVELS, any game:
  ONLY= classes, wisdom, money) trains every class to its last level (L1-L5:
  one level, to-hit, saves, hit points, slots never worse), the cleric's
  Wisdom bonus and the coin exchange's sums; `tools/playsim/party_check.inc`
  (P1-P7: hit points, coins / charges wrapping, memorized past the slots,
  abilities, levels) runs on every monkey action - MCAMP=n biases the
  monkey to the camp's screens. Round 3: `behave economy` (-DBEHAVE_ECONOMY, any
  game; ONLY= weight, armour, sell, id, buy, share, appraise, cheats,
  wear, rest) checks money, goods and weight against each GAME.OVR's
  routine (addresses in the .inc), and `sweep <folder> campfuzz <seed>
  <n>` (camp_fuzz.inc: CF1 no money made in camp, CF2 no items
  multiplied, CF3 weight up to date; CFRING=1 traces) plays the camp.
  Blind-spot checks (2026-11-06; every game, the run.sh env per game):
  `sweep <folder> navcheck <seed> <n>` (nav_check.inc, no hooks needed;
  NCHEAT=4 MCAMP=4 NFIGHT=15, NAVSHOT=dir canvases to scratch) - the
  monkey with each settled menu / list driven by play::nav / nav_point /
  tap_highlight: N1 menu word boxed, N2 one list line boxed, N3 Left /
  Right, N4 Up / Down, N5 Select = the tap's target, N6 place kept after
  a pick; Modify (NMODIFY=40: every boot and n/2 % of exploring turns
  open the Trainer, n % of its party menu's actions go into Modify): M1
  Up / Down to the menu line within 9 and back, M2 its word boxed and
  moved, M3 Select = the word's tap, M4 an item's Left / Right =
  modify_step and only that item marked, M5 Select on the name = the
  keyboard; `fightfuzz` with FXCHECK=1 FUZZTICK=1 FXSPEED=0 / 4 / 9
  (fx_check.inc, play_fight.inc CYD_TEST_FX): W1-W5 waits, F1-F3 skull /
  field / sweep order (FUZZSWEEP=1 makes sweeps), K8 Show Rolls, K9 the
  Battle view; `behave features` (-DBEHAVE_FEATURES: K1-K7 cheats, Camp
  Fix, Keep Memorizing, Party view) and `behave levels` ONLY=maxhp.
  Round 4 (2026-11-07): `behave rules4` (-DBEHAVE_MATRIX -DBEHAVE_ROUND4,
  any game, the levels env; ONLY= table, turn, former, haste, moons,
  restore, rest) - the turn table found in the program by its contents,
  each game's turn routine (Curse / Pool / Gateway / Champions /
  Darkness-type), who may turn, Restoration and training's lost levels,
  Haste's ageing, poison / disease over a rest, the Krynn moons; facts in
  the Project's claude/rules_round4_facts.md.
  **Toggle checks** (Tom, 2026-11-17; changed 2026-11-27: NOT before every
  release - "a colossal waste of usage": the full run only when Tom asks,
  otherwise only the switches a change touches - those whose code it alters
  and those that act on what it alters): with -DCYD_TEST_HOOKS the engine notes each switch a check asks
  (TOGGLEMAP=1 ends each check line with them) and FIXOFF / ADNDOFF /
  ENHOFF (hex masks) hold switches off whatever the checks set.
  `tools/devkit/toggles_build.sh` (a binary a game: its behave part + the
  common suites + `behave toggles` - the Enhancements both ways),
  `toggles.sh base`, `toggles_each.sh` (each switch off by itself, every
  game and suite), `toggles.py <logs> base each <fixlist>` (per switch and
  game: the checks it decides; "changes OUTSIDE its games" = a games mask
  in `rules::kFixes` / `kAdnd` short of where the code acts),
  `toggles_host.sh` (the same on the host tests). A new switch needs a
  check that fails with it held off, in each game it lists.
- **Fuzzers** (the code review of 2026-12-01; `tools/devkit/fuzz/`): `fuzz_decoders` (build.sh there; a seed file's
  bytes changed, through the PDF / PNG / JPEG / DAX / HLIB readers under ASan + UBSan) and `fuzz_saves.sh` (damaged
  saves, or WHAT=files damaged game files, played by a sanitizer build of sweep). Run them after a change to a
  reader of the player's files; the review's findings are in `docs/CODE_REVIEW_TODO.md`.
  From its fixes (v0.258.1): a file the engine writes is closed with `close_checked()` (a failed last flush counts);
  a word read from a game's program is joined with `strlcat(..., sizeof buf)`, never `strcat`; a name the player
  types into a path is cleaned as `guy_base` cleans one; a save's renames go through its `SAVGAMx.NEW` list
  (`save_commit` / `finish_commits`); `plat::is_link` (weak `false`) before walking into a folder.
- **DOSBox here** (2026-10-12): the ORIGINAL games run on Claude's side -
  `apt-get install dosbox xdotool x11-apps imagemagick`, a virtual display
  (`Xvfb :5`), `DISPLAY=:5 SDL_AUDIODRIVER=dummy dosbox -conf <conf>`
  (autoexec: mount the game folder copy, start), keys with `xdotool`,
  screenshots with `xwd -root | convert` - for questions only the
  original can answer (what it shows / does somewhere). The DOS files
  from the Project's zips are all it needs (GOG's Linux builds are the
  same DOS games in DOSBox). Screenshots stay in scratch. Don't kill
  processes with `pkill -f` patterns that match the shell's own command.
  **Timing questions: run DOSBox as GOG does** (`cycles=fixed 3000` -
  GOG's confs say cycles=auto, which is 3,000 for these real-mode games);
  faster cycles hide the originals' drawing time (2026-12-05). The engine's
  own pace: the playsim's `REALTIME=1 FTICK=2` (the board's clock, the
  sound output fed as it plays) - its default 50 ms steps with no sound
  can't show a sound cut off or a page that flashes past.
- **Screenshots of engine screens** (2026-11-09): the S3 QEMU builds draw
  into frame buffers (the 5.0"'s Panel_Double 320x240; the 4.0" qemus3's
  `boards/qemu_fb.hpp` 480x320 under CYD_QEMU only) and TAPS.TXT's `shot
  <name>` dumps the real pixels over serial; `run_qemu.py --shots <dir>`
  writes PNGs; `tools/devkit/qemu_shots.sh` (Home -> Curse -> Play -> the
  Game menu's tabs, both sizes). The PNGs show game screens: scratch only.
- `tools/qemu/` (Tom, 2026-10-11: "if worth it"): the REAL firmware in
  Espressif's QEMU (qemu-system-xtensa, esp-develop-9.2.2; downloads from
  GitHub work here) - `pio run -c tools/qemu/qemu.ini -e qemu28` (the 2.8"
  ILI9341 build + -D CYD_QEMU: card over SD/MMC since QEMU has no
  SD-over-SPI, no touch calibration, taps from the card's
  /GOLDBOX/_QEMU/TAPS.TXT, heap printed), `run_qemu.py` makes the card
  image and runs it. For the board's own limits (heap, largest block,
  stack) the playsim can't show. No screen output (taps need known
  coordinates). Board builds stay byte-for-byte (`#if CYD_QEMU` only;
  the SD_MMC library lives in tools/qemu/lib so it never links there).
  The emulator build has no sound, no LittleFS (QEMU panics on internal
  flash writes) and prints every key's centre ("[qemu] key 'Play' at
  81,134") and each screen with its heap; taps are counted in polls
  (QEMU's polls are slow). It panics (cache error) now and then at boot
  - run_qemu.py retries boots; since 2026-10-12 the Play Test opens in it
  (Pool: Home, the game's page, Play - free 96.9 KB, largest block 80 KB
  at the title; the same before and after the platform layer).
  **The S3 in QEMU** (v0.103.1): `-e qemus3` (the S3 board's firmware,
  -D CYD_QEMU_FLASHCARD) and `run_qemu.py --s3`: QEMU's ESP32-S3 with
  8 MB octal PSRAM, the card a READ-ONLY FAT image in the flash's
  "card" partition (`tools/qemu/qemu_s3.csv`; QEMU's S3 has no SD/MMC,
  I2C or I2S - no touch, codec or saving there), DIO flash (QEMU's S3
  reads QIO flash 2 bytes late outside the cache). TAPS.TXT's `panic`
  crashes on purpose (the crash line's check). Pool's Play runs there.
- Game testing (Tom, 2026-10-10): "test the game" means BEHAVIOUR, not
  just crashes - every spell, item, monster ability, class / level,
  encounter and save field must do what the original does (a +1 long
  sword is +1 to hit AND +1 damage; Fireball does its dice, area and
  save; encounters fire where and when the script says; levels give the
  right HP, THAC0, saves, spells). Expected values come from the rules
  (AD&D tables the games use), the original program's own tables and the
  coab facts - never from our own code. The expectations live in the
  Project (claude/behaviour_facts.md), the checks in `sweep.cpp`'s
  `behave` mode; results reports stay out of the repo.
- Pool of Radiance (Tom, 2026-10-11: implement it next; SPEC 6b): facts
  in the Project's claude/poolrad_facts.md + claude/poolrad_screen_facts.md
  (also GBC/Resources docs - facts only). Differences from Curse go in
  `profile.variant` (zero = Curse); Pool's script addresses are moved to
  Curse's map by `ecl::vm_address` at decode time. `variant.unfinished`
  kept Play off the game page until Pool played: off since v0.85.0
  (Tom: playable 2026-10-11) - the next game starts with it on. Its GOG
  files: scratch /tmp/claude-0/games2/poolrad/...; the playsim takes
  GAME=1 for Pool. Journal table: `make_table.py poolrad` (tesseract
  finds its text headings). Pool's race checks (Podol Plaza patrols, the
  Temple of Bane's trap doors) are corrected, not copied (Tom, v0.85.1:
  its scripts get the race; SPEC 12). Pool's behaviour checks: sweep's
  `behave pool` (-DBEHAVE_POOL -DBEHAVE_SPELLS, GAME=1; ONLY= values, con,
  creation, train, modify, money, spells, fights), oracle
  /tmp/claude-0/bt/oracle_pool.txt from scratch `pool_oracle.py` (Pool's
  own tables + the facts' constants; never in the repo). The playsim's
  NEWGAME=1 starts a new game (the tour) with save A's party.
  Pool expectations: the Project's claude/poolrad_behaviour_facts.md.
  Pool's items and stat effects (item codes, item spells 0x17 higher,
  Strength in the record, the Manual): claude/poolrad_items_facts.md
  (v0.89.0); `items::passive` is each game's code table. Item tests
  (v0.89.1): sweep's `behave items` with ITEMS_BIN = every item of the
  game (testchars mode's ALLITEMS=1 ITEMS_OUT=...; both games must stay
  at 0 failures), and `behave itemtest` - the ITEMTEST characters read by
  Add Character from the game folder (ITEMTEST_REPORT=file: a line an
  item, for Tom).
- Secret of the Silver Blades (Tom, 2026-10-12: implementing now, in
  discrete chunks a commit each - his usage is limited, nothing may be
  lost; playable since v0.117.0 - Tom, 2026-10-18, Play on its page): facts and the plan in the Project's claude/secret_facts.md
  (sections 1-13) and claude/secret_facts_2.md (14 on), SPEC
  6c. Its GOG files: scratch /tmp/claude-0/games3/secret/...; game number
  3 (lwsim / playsim GAME=3). Its frame is code-drawn bars
  (`variant.bars`, tiles 52-59 through `variant.tile_window`), font in
  8X8D5 (`font_file`), scripts = Curse's opcodes but 0x3C / 0x41, block
  numbers unique across a family's files, areas 1-6 sharing them two by
  two - file (area + 1) / 2 (`area_by_block`, `play::open_area_dax`,
  `area_fmt`). Rule tables: `classes::Layout::secret` shapes.
  Records: `party::from_secret` (+ `Character::ext`, races renumbered).
  The playsim's Secret run: `GAME=3 SAVE=A sim <copy of its folder>`.
  Its behaviour checks: sweep's `behave secret` (-DCYD_TEST_HOOKS
  -DBEHAVE_SECRET, GAME=3; ONLY= values, train, level, vault, spells, monsters), oracle
  /tmp/claude-0/bt/oracle_secret.txt from scratch `secret_oracle.py`
  (Secret's own tables + the facts' constants; never in the repo). The
  playsim's SEED=n (the game's dice), FIGHTTYPE (typed when a fight asks
  a number), SAVECHECK (stored saves against the tables), GROUNDS (the
  field's ground values). Scratch tools:
  /tmp/claude-0/secret (ops.py: the interpreter's operand counts,
  ecltrace: every block followed from its entry points, py/match.py:
  DOSBox screenshots matched against tiles, lw/lwsim.cpp: the Screen /
  Walk Tests on the PC). DOSBox: `usescancodes=false` makes Return and
  letters work.
- Pools of Darkness (Tom, 2026-10-17: next after Secret; playable since
  v0.141.0, Play on its page): facts in the
  Project's claude/darkness_facts.md, SPEC 6d. Its GOG files: scratch
  /tmp/claude-0/games2/darkness/...; game number 4; the unpacked program
  /tmp/claude-0/dk/game.bin (data segment image 0x9E70); scratch tools in
  /tmp/claude-0/dk/tools (ecldk: the scripts decoded with its operand
  counts).
- PortMaster ports are a stretch goal (Tom): keep everything portable.
  Tom, 2026-11-01: a PortMaster version and an Android version are planned
  "sequels" after the CYD work (not now): the route is an SDL2 front end
  (the engine / game code already builds on the PC; the src/ui screens and
  hal are the board-bound parts) - keep new code off Arduino / LovyanGFX
  outside src/ui and src/hal.
  **The PortMaster port is its own repo since 2026-11-14**
  (`tomtombombadil/PM-GoldBoxGameEngine`, Claude manages it; its Claude
  Project "PM-GoldBoxGameEngine"): it builds `src/engine` + `src/game/play.cpp`
  from this repo as a pinned submodule, unchanged, through `play.h` and
  `src/platform/*.h` only - so those headers are an interface another repo
  depends on: change a signature there and the port must follow. From that
  session only bug fixes come here, plus what Tom OKs for the port (v0.196.52:
  `play::exit_point`, the menu line's Exit word for a handheld's Back
  button - Tom, 2026-11-14; the boards don't call it; v0.200.9:
  `play::titles()`, the title screens are up - Tom, 2026-11-15). The game code may
  use only standard C / C++ library calls plus strlcpy / strlcat (the port
  supplies those two for old glibc).
- Game screens (Walk Test, Play Test now, the games later): canvas 1:1 at the top left
  (`frame::set_left`), controls below it, on 480x320 the Enhanced Map/Party Display strip on
  the right (SPEC section 4). Which map / walls an area uses comes from its
  ECL script (`ecl::find_map_load`), never from tables in the repo.
- Portability (SPEC section 11): game logic takes key events like the
  original (letters, arrows / keypad, Enter, Esc); the CYD front end turns
  taps into keys. Nothing platform-specific in `src/engine/`.
  **The platform layer** (Tom, 2026-10-12, v0.91.1: "Separating the game
  logic from the hardware its running on is an important part"):
  `src/game/` (play.cpp, play_fight.inc, look, walk) and `src/engine/`
  use ONLY `src/platform/*.h` for the machine - `plat::now_ms / log /
  free_heap / largest_block`, `plat::File / open / exists / remove /
  mkdir / card_ready / FileSource`, `audio_*` (platform/audio.h),
  `memlog::` (platform/memlog.h). Never Arduino.h, Serial, millis,
  fs::File, sd_fs(), heap_caps or board headers there (CI compiles
  src/game with only -Isrc). Boards: `hal/platform_esp32.cpp` (+ audio,
  memlog); PC: `tools/host/` (the playsim / sweep build with
  `-Itools/host -Isrc ... tools/host/*.cpp`; `pc::card_root()` is the
  folder standing for /GOLDBOX; the driver owns `g_now`).
  `tools/host_tests/test_platform.cpp` tests the PC side.
- Stream DAX blocks (`dax::RleReader`) instead of loading whole blocks where
  possible; RAM is tight (largest free block ~75-110 KB). Static RAM counts
  too: the heap block right after .bss shrinks with every static byte
  (v0.21.0's WiFi link took ~23 KB static and the 4.0" Play Test ran out).
  So: big tables only on the heap while their screen is open (the asset
  viewer's `Assets`), the Play Test's state in pieces (Data, World,
  GameState, Party each a block of its own), and check `pio run` RAM
  (DRAM .bss) before / after any change that links a new library.
  The boards have NO PSRAM (GPIO 16 / 17, the original ESP32's PSRAM pins,
  drive the RGB LED; Settings shows "no PSRAM"). loop() has Arduino's 8 KB
  stack on the classic boards, 16 KB on the S3 / C5 (main.cpp; v0.103.3:
  Play's start left under 200 bytes of the 8 KB and Tom's S3, whose
  SD/MMC driver goes deeper, crashed there - PC 0xfffffffe, backtrace
  corrupted). **Stack is watched like the heap**: every memory-log line
  ends "stack left N" (loop()'s, never used so far; QEMU's mem lines too);
  under ~1 KB is a crash waiting. Keep 0.5 KB locals (a `plat::FileSource`
  is 512 bytes of buffer) out of deep chains - split them into
  `__attribute__((noinline))` steps as play::open's (`open_program`,
  `open_tiles`, `open_sky`, `open_script_words`, `load_party_text`); check
  frames with `PLATFORMIO_BUILD_FLAGS=-fstack-usage` (.su files). QEMU
  (v0.103.3): classic 2.1 KB left at Play, 1.5 KB at a fight's start;
  deep work (PNG / PDF / JPEG: the scan's icons and journals, the
  journal book, Home's icon decode) runs via `hal/bigstack.h` on a 16 KB
  stack of its own only while it runs. The SD card mounts with 3 file
  slots (~4 KB of RAM each; 4 until v0.85.7): never more than 3 files
  open at once (the playsim's card has 3 too - SLOTS=n to try others).
  v0.22.0: static RAM 48 KB (v0.20.0 63 KB, v0.21.0 90 KB).
- **Memory is the scarcest thing (Tom, 2026-10-11).** The budget on a
  320x240 board: ~137 KB free at Home with the 64 KB canvas, ~169 KB
  since v0.87.0's 32 KB one (QEMU: 173 KB, largest block 110 KB); the Play
  Test keeps ~82 KB (Data 21.6, Party 13.8, World 13.5, GameState 12.8,
  Names 5.4, Ground 4, the VM, sound 3.6); a fight adds Fight ~10.5 KB +
  Battle 14.6 KB + its monsters' records. Tom's 3.2" ran out at a fight's
  start (free 12 KB). Rules: (1) **the memory log** - `hal/memlog.*`
  writes `_CYD/MEMORY.TXT` (Settings - Logs - Memory; the last session's
  as MEMORY.OLD): screen changes, areas, fights, saves / loads, every
  "not enough memory", a line a minute while playing, LOW when the
  largest block drops under 24 KB - new heavy features note themselves
  there; (2) what a screen doesn't use waits on the card while a bigger
  one runs (`frame::park` the canvas for the book; the 3D view's walls
  park to `_CYD/WORLD.TMP` during a fight and the field's tiles use their
  memory - `park_world`; since v0.136.1 the script's code (7.5 KB) parks
  to `_CYD/CODE.TMP` during a fight - the script runs nothing then - and
  its memory plus the 3D view's past the field's tiles is the fight's
  **arena** for the fighters and pictures, overflow on the heap); (3) no fixed-size word tables (the fight's words
  are packed: `wbuf` / `woff`); (4) before / after any change that adds a
  long-lived block, measure: the playsim's `SIZES=1` (the big blocks'
  sizes), sweep's `memloop` (one session, fight after fight: the heap in
  use stays flat) and `HEAPLOG=1` on a monkey run; (5) **the heap by
  call site**: link `tools/playsim/heapprof.cpp` into the playsim
  (`-fno-omit-frame-pointer ... -Wl,--wrap=malloc,--wrap=free,--wrap=calloc,--wrap=realloc -ldl`)
  and run with HEAPPROF=1 - each fight's start, every third round and the
  highest point, biggest first (addr2line the sites); (6) **recovery**
  (Tom, 2026-10-12: "proactive methods ... ways to recover"):
  `play::make_room(kb, what)` before a big load drops what reads again -
  the sound playing, then (only while exploring) the healing words and
  the magic tables - each drop a memory-log line; `tidy_memory()` does it
  every 5 s while exploring when the largest block is under 32 KB; a
  fight ends with the magic tables dropped; a sound in a fight is left
  out (logged) when the largest block is under 10 KB. The playsim's
  LOWMEM=kb pretends memory is that low (every drop path runs). Tom's
  4.0" log (v0.85.7): Play 78 KB, a fight's start left 24 KB, mid-fight
  8 then 1 KB; v0.86.1 cut a fight ~12 KB (fighters as many as the fight
  has, not 71; the pages' lines in one 2 KB pool). (7) **the budget**:
  the playsim's fights `SAVE=A RUNAT=8AC2 FIGHT=1` (Curse) and `GAME=1
  SAVE=A RUNAT=85F9 FIGHT=1` (Pool) and `GAME=4 SAVE=A CHOICES=0
  RUNAT=85BB FIGHT=1` (Darkness, 30 monsters) with heapprof linked and
  BUDGET=150 must stay within 150 KB at their highest point (the 32 KB
  canvas included; v0.87.1: 145 / 143 KB, was 195 at v0.85.7; v0.136.1:
  Curse 132, Pool 133, Darkness 150.6 of 153.6; v0.138.0: 128 / 130 /
  145 - a group's monsters share one record, Darkness's summoning
  reserve of 10 included). Measure with no out/
  folder in the run's directory and a `_CYD` folder beside the game
  folder. Raise it only with a reason. Also since v0.87.1: the picture animation's DAX index
  (3 KB) only while a picture animates; the magic tables load alone
  (`MagicRules`, 4.7 KB) instead of in character making's 6.9 KB block.
  Screens' peaks (2026-11-07, playsim `SCREENMEM=` + heapprof, save A,
  all nine games): exploring 107-126 KB; training / Modify / creation /
  Human / Knight Change +8-12 KB (biggest block 4-7.4 KB, the Dark
  Queen's), camp magic +7-11, Merchant +13-16 (Treasures 141.7, block
  13 KB), icon editor +15-19 (Treasures 144.5), the Dark Queen's
  creation + Modify 134.1 (two Makings); the heap is back where it was
  after each, and after a fight (QEMU 2.8", Curse exploring: free 78-86
  KB, largest block 67 KB; mid-fight 66 / 55). A rule tables' load asks
  `make_room(8)` first (the magic tables may go at the party menu too).
  (8) **careful cuts** (Tom, 2026-10-12): a reduction must not take away
  what a later game needs - the fighters are the fight's own plus
  `combat::kSpareFighters` (8) for any that join mid-fight (summons,
  allies in stages - Curse / Pool have none: coab's LOAD MONSTERs all come
  before the fight), taken with `combat::add_fighter` (nullptr: full).
  (9) **sound** (Tom: "Prioritize the hit and miss sounds"): the sounds
  are synthesised from the player's own driver byte code (3.6 KB - nothing
  to compress); what costs is the output (task + DAC ~7 KB). A fight holds
  it from start to end (`audio_hold`, `play::sound_hold`; the memory log
  says if it couldn't) and make_room never drops a held output; outside
  that, a sound may be left out when memory is low, but never Hit or Miss.
- **Music** (Tom, 2026-11-14: rendered at scan time, played from the
  card): the games' own music drivers (MicroMagic's MUSIC.DAX block 0;
  the Dark Queen's Miles AIL 2 ADLIB.ADV + INSTR.AD through the AIL API -
  `render_ail`, profile `music_ail`; its ending's picture show, PROGRAM 1
  = `Wait::Finale`, profile `finale` from tools/devkit/oracles/qfinal.py,
  v0.200.0; Champions' Electronic Arts MIDI.DAX
  driver + SOUND.DAX - `render_ea`, `music_ea`; v0.199.0) are RUN in the engine's own x86
  interpreter (`engine/x86.*`) on the player's board at scan time - the
  player's code, never copied (Unicorn's run of the same driver is the
  oracle: tools/devkit/music) - their AdLib writes into ymfm's YM3812
  (BSD-3, `engine/third_party/ymfm`), 16-bit 22,050 Hz WAVs in
  `_CYD/<folder>/` (Tom, v0.198.0; I2S boards play them 16-bit through
  `audio_play16` - platform/audio.h, weak stand-ins in play.cpp for the
  PortMaster port; DAC boards 8-bit); only the AdLib versions (Tom); a sound effect stops
  the music (the originals'). Every renderer has a Unicorn oracle and a
  DOSBox check (tools/devkit/music). SPEC 5b; the Project's claude/music_facts.md.
- **The Gold Box Companion's music packs** (Tom, 2026-12-04): the PortMaster and Android builds ONLY - never the
  CYD boards. The player's own `GBC/Music` folder (the Companion's mood folders + its text file a game, `area_NNN`
  = the script block), played as GBC_Audio plays it (World / Combat / Victory / an area's folder). Settings' Music
  becomes a choice of three there: None, AdLib (the games' own songs, as now), GBC Music. The engine's part is
  small and platform-free: what is happening for the music (`dev_where`'s area / block, `fighting()`, the overland,
  a fight won); decoding, mixing and the menu are the front end's (PM repo, which the Android app builds).
- Toolchain: pioarduino platform 55.03.312-1 (Arduino-ESP32 3.3.x), LovyanGFX
  1.2.x, huge_app.csv (no OTA - the web flasher is the update path).
- The boards compile C++ as gnu++2b: an aggregate's initializer is all
  designated or all positional, never mixed (v0.144.0's Gateway profile
  broke every board build while the host tests passed). Before a push:
  `g++ -std=gnu++2b -fsyntax-only -Isrc` on src/engine/*.cpp and
  src/game/{play,look,walk}.cpp - and check CI's result after it.
- **A new member of a struct some profiles fill positionally (`combat::Facts`, ...) goes at its end** (2026-12-15:
  `mirror_shift` put after `mirror_plain` took the next positional value in Curse's facts - 0 in place of 4 - and the
  build was clean); then check the new member's value in each game, not only that it compiles.
- **Nothing worth keeping lives only in scratch** (Tom, 2026-11-08: the
  cloud machine was replaced and the scratch tools - oracle generators,
  the DOSBox differ, run scripts, test saves - were lost): every check
  script and tool goes in the repo (`tools/devkit/`, no game bytes) the
  day it works, and is committed and pushed then; what can't be in the
  repo (a GPL DOSBox patch, test saves made from the games) goes to the
  Project. Only game files, unpacked programs, oracle OUTPUTS and
  screenshots stay in scratch - each must be remade by a committed script.
- Claude's local builds: PlatformIO in a venv; the proxy CA must be appended to
  the certifi bundles under the venv and `~/.platformio/penv` or downloads fail.

## UI rules (Tom's, from CYD-Classic-Games)
- Big targets; taps act on release at the PRESS point; no drag / swipe
  except as below.
- No "are you sure" confirmations. Title Case for keys and headings; status
  and help lines in sentence case.
- Long-press only with Tom's OK, never the only way to do something.
- Dragging (Tom, 2026-10-09) only where something scrolls, slides or pans
  (the logs, the brightness slider, the journal entry and book pictures -
  those move when the stylus lifts) and never the only way: taps do it too.
- Picture viewers' keys (Tom, 2026-10-09): Back | Zoom | Prev Page | Next
  Page; Zoom cycles levels, the key names the level shown. Since
  2026-10-24 (Tom: "Width should be a column width"; SPEC 7): Column (the
  start: a column / piece across the screen) and Whole; no Full Size; the
  book shows a page a column at a time; map entries add Turn (a quarter
  turn, the long side along the screen's).
- Tap highlight (Tom, 2026-10-09): what a tap acts on lights up FIRST,
  before any slow work - AS THE STYLUS TOUCHES (Tom, 2026-10-17,
  v0.104.0: `ui::poll_press` then `ui::poll_tap`; the tap still acts on
  release at the press point; a drag puts it back) - engine keys get a bright ring (`ui::tap_flash`,
  every key drawn with ui::key / key2 / key_arrow is known), the game
  screen's menu words, list lines and party menu lines turn to the
  highlight colour (`play::tap_highlight`); one already lit blinks off and
  on. New tappable things must take part.
- Modify Character shows ONE highlight (Tom, 2026-11-14, v0.197.1, from
  the PortMaster port's buttons): the item being changed in its colour
  while the cursor keys are on the items, the menu line's word unboxed
  then; on the menu line (Up from the first item / Down from the name) the
  word boxed and no item marked (`mod_menu`, `menu_unlit`). A cue for
  where the next press acts - new screens with two places follow it.
- **Menu highlight - one rule for every game** (Tom, 2026-10-24: "My
  preferences about the highlight should be on ALL games"; features.h
  `CYD_MENU_HIGHLIGHT`, play.cpp `hl_apply` / `hl_remember` / `hl_plain`):
  the highlighted word is a white box round the whole word (lists' lines
  too - never only white letters); a menu starts on its first word; after
  a pick the highlight stays where it was - the same menu or question
  shown again (a reroll, a menu back after the one it opened, the next
  fighter's menu) starts on the word picked last. Kept exceptions,
  decided before: questions start on the word their game starts them on
  (No; Darkness's / Gateway's Yes), and Darkness's menus with a place of
  their own (`hl_own`, Alter's / the icon editor's kept place); the party
  list beside a menu line keeps its chosen member in white letters as the
  originals do, no box (Tom, 2026-11-06). New menus
  go through `show_menu_line` and so take part.
- Tap on Play shows "Loading <game>..." at once (Tom, 2026-10-24;
  viewer.cpp `draw_loading`) until the game's first screen is drawn.
- Slow work inside a tap puts its message up first (`play::present_now`;
  Tom, v0.85.5: saving shows "Saving to slot A...").
- Errors stay on screen until tapped (Tom, 2026-10-09) - never timed. The
  games' own timed messages ("Not enough Money.") stay at least 1 s or
  until a tap (Tom, 2026-11-10: they flashed past unread - Readable
  Messages, `CYD_READ_TIME`; off = the games' timing); fights keep the
  Speed setting. New timed text goes through `play::read_ms`, and
  sweep's `flashcheck` must stay at 0 in every game.
- Sounds: go easy - no sound on plain key presses.
- Game sound (Tom, 2026-10-09): the games' own sound effects, both ways
  the originals offered - **Tandy 1000** (the 3-voice + noise chip; the
  DEFAULT, era fans agree it's far better) and the **PC speaker** - plus
  Off, in Settings with a volume slider. Tandy whether or not a speaker is
  connected (Tom, v0.40.1: no first-start question - it hung the 3.2"; the
  player changes it in Settings). Later games'
  AdLib / Sound Blaster: when we get to them. Curse's sound driver and its
  data live in START.EXE (facts: the Project's claude/sound_facts.md); our
  own sequencer + synth (`engine/sound.*`) plays the player's byte code, read
  at run time; output on the DAC (GPIO 26, `hal/audio.*`).

## Versions and releases
- **Development mode** (Tom, 2026-10-23: "limit the number of tokens spent
  on pushing new releases, and focus on development ... Once we get back
  to a stage when I'm doing a lot of testing of the games, we'll revert"):
  merge and commit locally as work lands, but push to main (and sync SPEC
  / TODO to the Project) only at milestones - a game or a big chunk of
  one done - not after every merge; keep docs edits brief. Game order
  now: finish Pools of Darkness, then the Savage Frontier games (Gateway,
  then Treasures) without waiting for Tom's input on routine choices
  (follow the originals; fixes behind Game Fixes; note open questions in
  TODO), then the Krynn games (Tom, 2026-10-23).
- **Full play testing** (Tom, 2026-10-30, after every game became
  playable): first an in-depth code review and its fixes, then play each
  game through from start to finish in the engine and compare it with
  the original in DOSBox - the original series first (Pool, Curse,
  Secret, Darkness), then Savage Frontier, then Krynn. Everything but our
  deliberate changes (SPEC 12, Game Fixes, comforts) must behave exactly
  as the original. Save often (before and after fights); healing /
  resting the party to get on is allowed - the point is the behaviour,
  not winning. Method (Tom, 2026-10-30: "side by side"): the SAME
  actions, as a player, in the engine and in DOSBox at the same time -
  the same inputs step by step, both screens compared after each step
  (text, menus, pictures, numbers, position); saves only for a common
  start, checkpoints and recovery. Random numbers: follow the original's
  generator where practical so fights match roll for roll; otherwise
  re-sync from the same save after each fight and compare it by its
  rules. Findings,
  fixes and progress per game in docs/TODO.md / the Project's
  claude/playtest_<game>.md.
- **Testing method since 2026-11-06** (Tom approved, after a cost review:
  side-by-side walks ~125k tokens a fix and blind to timing, frames
  within an attack, the board's cursor keys / taps and our own
  features): (1) no more full side-by-side walks - only targeted ones
  for a specific question (the fast differ /tmp/claude-0/pt/auto);
  (2) rule checks first (fight_check / fuzz / matrix / levels /
  economy / campfuzz; ~70k tokens a fix); (3) new checks for the blind
  spots - waits against the originals' delay rules, the frames within
  an attack (sweeps, skulls, flights), the real cursor-key / tap layer
  on every list and menu (the highlight moves, Select acts), and our
  own features (cheats, comforts) against what Tom specified; (4) every
  bug Tom reports: fix it, then check every screen / game of that kind
  so it can't recur elsewhere. Never report "tested" without saying what
  the checks compared against what.
- **Function checks, not reproductions** (Tom, 2026-11-16: "You're
  function checking not reproducing a long string of events ... it is the
  randomness that makes the game replayable"): a test asks, when the
  player does X, does the engine treat it as the game does, and are the
  results within the bounds the rules and the original's code allow -
  Hold Person: a save? held on a failure, not on a pass, for how long,
  what held means. Expected behaviour from the AD&D rules, the
  original's code and its tables; never chase the same dice rolls or a
  long identical run (the differ's TPSEED / randlog only to reach a
  place or to answer one specific question). DOSBox side by side only
  for what the screen shows.
- **Play-throughs** (Tom, 2026-11-16): play each game through in the
  engine as a player would, PoolRad first - a new party rolled up, then
  adventuring to the end, a walkthrough guide from the web for where to
  go, cheats (the Cheats tab, saves, healing) rather than failing over and
  over. No grinding (Tom, 2026-11-16): one or two random encounters to
  see they work, then the experience granted (a save edited on the PC)
  to the levels the guides give for the next area - never go in too low.
  No trips back to town to rest, sell or train: the Cheats tab's Healer,
  Sanctuary, Merchant and Trainer do it where the party stands (Tom: part
  of why they're in).
  The check: every triggered event fires at the right time and
  place, every chain of events that leads to the ending works, and a
  player can play and enjoy the game to its completion. Findings and
  progress in the Project's claude/playtest_<game>.md and docs/TODO.md.
- **AD&D rules from the books only** (Tom, 2026-11-23): what AD&D 1E says
  comes from the official books (TSR / Wizards of the Coast: PHB, DMG,
  Unearthed Arcana, official errata / Sage Advice) - never from fan sites,
  forums or summaries online. Without the book's page in hand, say the rule
  is unchecked. Tom's copies: the Project's "1st Edition.zip" (PHB, DMG,
  Unearthed Arcana - Premium Editions; unzip to scratch, `pdftotext`; cite
  the printed page).
- **Standing answer for originals' mistakes** (Tom, 2026-10-23): the game
  keeps the original's behaviour; the fixed (AD&D) version goes behind
  Game Fixes - don't ask, just do it and list each such case in the
  summary to Tom (and SPEC 12).
- Semantic versioning from `VERSION` (started 0.1.0, 2026-10-06). Bump it in
  every push to main that changes the firmware (fix = Z, feature = Y).
- Every push to main: CI runs host tests, builds every board, redeploys the
  web flasher. Tom tests by flashing from there. The flasher's manifest
  and firmware URLs carry `?v=<version>` (2026-10-16: GitHub Pages lets a
  browser keep a file 10 minutes, and a board flashed again within that
  got the previous build while the page showed the new version).
- **The web flasher's game list** (Tom, 2026-10-24): `web/index.html`'s
  "Games" section lists every game by series, in order, with its status -
  playable (Tom has played it), in testing (Play on, Tom testing),
  in development, planned. Update it in the push that changes a status.
- **Don't publish a release unless Tom asks for one.** Releases: Actions ->
  Build -> Run workflow with `release_tag` = `v` + VERSION (API
  workflow_dispatch; Claude can't push tags).
