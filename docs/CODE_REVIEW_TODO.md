# Code review, 2026-12-01 - findings to fix (nothing fixed yet)

Tom asked for a strict pull-request style review of the engine (bugs, security, error handling, performance and
architecture; no style nitpicks) with the findings recorded here and **nothing fixed until he says so**. Reviewed at
v0.258.0 (commit 7821894).

**What was looked at.** By reading: the file readers (`dax`, `exepack`, `hlib`, `geo`, `inflate`, `savegame`,
`party` records, `log_pack`), the script machine's memory access (`ecl_vm` get / set / strings), the x86
interpreter's memory bus, the save path (`save_game_now`, `save_commit`), Clean Up Game Files (`tidy`), the boards'
platform layer, sound task and touch task, settings, the Character Editor, Developer Mode, the log page
(`web/l/index.html`) and the CI workflow. By tools: cppcheck over `src/engine` + `src/game` (no real finding), g++
`-O2 -Wall -Wextra` with the flow warnings, and two fuzzers written for this review (`tools/devkit/fuzz/`):
- `fuzz_decoders` - mutated files through the PDF, PDF-text, PNG / icon, JPEG (both decoders), DAX picture / map
  and HLIB readers under ASan + UBSan: about 24,000 damaged copies; two reports (M4, m1), no memory error.
- `fuzz_saves.sh` - damaged saves, and damaged game files, played by sweep's monkey / fightfuzz under ASan + UBSan:
  215 copies over Curse, Secret, Darkness and the Dark Queen, and 60 copies of Curse with 20-200 bytes of its
  GAME.OVR changed; no report. (Those drivers fight on Quick: the hand-played fight menus - C1 - are not on their
  way, which is why C1 was found by reading and shown by a hand-made file.)

**Not reviewed line by line:** most of `play.cpp` / `play_fight.inc` / `combat.cpp` / `viewer.cpp` (about 50,000
lines - sampled where file data or typed text reaches a buffer), `cluebook*.cpp`, `journal*.cpp`, the board
drivers, and the PortMaster / Android repos. The fuzz runs are short: they lower the odds of a parser bug, they
don't rule one out.

## Critical

- [ ] **C1. Stack buffer overflow in the fight menus from the game's own words** - `src/game/play_fight.inc`
  `fight_menu` (`char words[80]`, the `strcat`s at 4535-4546), `done_menu` (`words[64]`, 5056-5059), `speed_menu`
  (`words[32]`, 5078-5080). Each word is read from the player's GAME.OVR / program and may be 71 characters
  (`load_fight_words`: `char t[72]`); up to seven are joined with no length check. The genuine GOG / Steam files
  total about 44 characters, so it never shows with them - but a program is recognised by its two sizes only
  (`profile::find`, profile.cpp 4913), so a patched or translated file of the same size, or one a worn card has
  damaged, is accepted. **Shown:** Curse's GAME.OVR with the six fight words made 70 letters each (file size
  unchanged), a fight opened in the playsim: "*** buffer overflow detected ***" (glibc's strcat check). On the
  boards (no such check) it overwrites the stack.
  Fix: (a) `strlcat(words, fw(...), sizeof words)` at all 14 sites (a helper `add_word`); (b) check the program's
  and the overlay's checksum against the profile (`exepack::checksum` is already computed for PROGRAM.BIN) and
  refuse a changed file as "a release the engine doesn't know" - that closes the whole class (every table read
  from the program is trusted the same way).

## Major

- [ ] **M1. A typed file name goes into a path unchecked** - `src/game/play.cpp` 22659-22663 (`new_base` from
  `input_buf`), used at 6833 and 8561 ("not cleaned, as the original"); `input_key` accepts every character from
  space to `Z` (22690), which includes `/ . : * ? " < >`. `../../X` (8 characters allowed) writes the character's
  files outside the save folder; `? * :` make a name FAT refuses. The boards' keyboard has no `/` (viewer.cpp 3337)
  so there it is only a failed write; the PortMaster and Android front ends pass any typed character.
  Fix: clean the typed name as `guy_base` cleans a character's (play.cpp 6005) - drop ``" .*,?/\:;|<>\"+=[]"`` -
  and refuse an empty result.
- [ ] **M2. A monster's record change is dropped without a word when memory is short** -
  `src/engine/combat.cpp` 45: `if (uint8_t* r = whole()) r[off] = v;`. Past 24 changed bytes a monster needs a
  422-byte record of its own; when that `malloc` fails the write (hit points, a status) is lost and the fight goes
  on with the old value. Fights have run at 1-8 KB free on the classic boards.
  Fix: `Monster::set` returns false and sets a `lost_write` flag on the battle; the fight's tick sees it, calls
  `make_room`, retries, and if it still fails says "Not enough memory" (errors log + memory log) instead of
  playing on.
- [ ] **M3. A save is not safe against a power cut while it is committed** - `src/game/play.cpp` 5276
  `stage_end` / 5325 `save_commit`: every file is written under `name~` first (good), then about twenty renames
  follow one by one, and `plat::rename` on the boards is remove-then-rename (`platform_esp32.cpp` 142). Power lost
  in between leaves some members' files new and the rest old; nothing at load looks for left-over `~` files or
  finishes the job. Fix: write a small marker (`SAVGAMx.NEW`, the staged names) before the first rename and
  delete it after the last; at Load (and Play's start) a marker found = finish the renames, then delete it.
- [ ] **M4. The JPEG quarter-size decoder shifts by a size it never checks** - `src/engine/jpeg_thumb.cpp` 112
  `bits(int k)` / 134 `extend(int s)`: `s` is a Huffman symbol straight from the file (0-255); `acc >> (32 - k)`
  and `1 << (s - 1)` are undefined past 16 bits (fuzzer: "shift exponent -69 is negative", seed 228). ASan found no
  memory error behind it (1,200 copies) - the picture is garbage - but it is undefined behaviour on damaged box
  art. Fix: in `bits`, `if (k < 0 || k > 16) { bad = true; return 0; }`.
- [ ] **M5. Clean Up Game Files follows links out of the games folder (Linux ports)** - `src/game/tidy.cpp` `walk`
  takes whatever the platform lists; the PortMaster front end's listing (`platform_sdl.cpp` 181-184, 246-249)
  resolves a symbolic link with `stat`, so a link inside a game's folder to another folder is walked and its
  `.txt .ini .log .exe .dll ...` files removed by the rules. FAT cards and Android's shared storage have no links.
  Fix (platform layers - PM repo and `tools/host`): `lstat`, and never list a link as a folder; in `tidy::walk`,
  stop at depth 8 already - keep.
- [ ] **M6. The Character Editor's catalogue opens the file once a name** - `src/game/play_edit.inc` 853
  `ed_cat_name` -> 813 `ed_cat_read` (open, seek, read, close), and 863 `ed_cat_find` calls it for every row up
  to the letter: a jump to "S" in a 250-item catalogue is some 200 opens on the card. Not timed on a board.
  Fix: keep the file open while the list shows (or read the 17-byte rows a page at a time into `ed`), and find a
  letter by bisection - the rows are in name order.
- [ ] **M7. `play.cpp` is one 35,000-line translation unit on file-scope state** - `src/game/play.cpp` (23,095
  lines) includes `play_fight.inc` (8,558), `play_queen*.inc`, `play_edit.inc`, `play_quick.inc`, `play_dev.inc`
  inside its anonymous namespace; the game's state is a few hundred file-scope variables (`d`, `pt`, `vm`, `fg`,
  `screen`, `cheat`, `menu` ...). Consequences: nothing in it can be unit-tested without booting a whole game (the
  host tests cover `src/engine` only); every public `play::` call depends on call order (most guard `d`, by hand);
  one instance only; a 1-2 minute rebuild for any change. Fix, in steps, no behaviour change: a `Session` struct
  for the state, an internal header (`play_internal.h`), then the .inc files as translation units of their own
  (fight, camp / shops, creation, the cheats, the Dark Queen).

## Minor

- [ ] **m1. TJpgDec's IDCT overflows a signed int on damaged data** - `src/engine/third_party/tjpgd.inc` 650
  (fuzzer, seed 18). Third-party; arithmetic only. Fix: the multiply in `unsigned` / `int64_t`, or leave and note.
- [ ] **m2. Item-name table guard is one short** - `src/game/play.cpp` 14909: `pp.stride >= 41` but `e[41]` is
  read (14919) - needs `>= 42` (the profiles use 42); and the loop at 14913 doesn't stop at `Data::kItems` when the
  word loop above it has already added entries (no profile sets both today). Fix: `>= 42`, `&& d->items < kItems`.
- [ ] **m3. `music_stop` frees before it clears, and spins** - `src/game/play.cpp` 684-686: `delete mus; mus =
  nullptr;` - a sound task still alive (after `audio_stop`'s 1 s limit) can read the freed pointer. Fix: `auto* m =
  mus; mus = nullptr; while (mus_rendering.load()) {} delete m;`.
- [ ] **m4. The sound output's filler and its context change in two steps** - `src/hal/audio.cpp` 433-436, 445,
  515: `fill_fn` then `fill_ctx`, read by the sound task meanwhile (benign with today's callers - each filler
  ignores or matches the other's context). `task`, `fill_fn`, `fill_ctx` aren't atomic. Fix: one
  `std::atomic<const Fill*>` to a `{fn, fn16, ctx}` struct.
- [ ] **m5. The touch queue's indexes are `volatile int`** - `src/ui/ui.cpp` 124 (one writer, one reader, two
  cores). Works on these chips; `std::atomic<int>` says what is meant. A full queue drops an Up (a lost tap, not a
  stuck one).
- [ ] **m6. A failed write is not seen in three places** - `settings_save` (`src/app/settings.cpp` 77),
  `snapshot_now`'s vault copy (`play.cpp` 5501), and every `plat::File::close()` (it returns nothing, so an error
  at the last flush of a save is not reported). Fix: check `write`'s count; give `close()` a bool on the platform
  layer and use it in `write_file` / `save_game_now`.
- [ ] **m7. A pulled card is only forgotten by a rescan** - `sd_lost()` has one caller (`src/ui/viewer.cpp`
  1728); pulled and put back mid-game, every read and save fails until a restart or a rescan. Fix: on a failed
  `plat::open` of a file that should exist, `sd_lost()` + `sd_begin()` once, then try again.
- [ ] **m8. Developer Mode's jump leaves the game half-moved when the script doesn't load** -
  `src/game/play_dev.inc` 112-117: the area and script numbers are set before `load_script` is tried. Fix: load
  first (or put the old numbers back on failure). Also 87: `const dax::Index idx = d->idx;` copies 3 KB onto the
  stack - a reference, or `static`.
- [ ] **m9. An empty or damaged word table gives an empty menu, no message** - `text::read_pascal` refuses a
  string with a control byte (right), and the fight menu then shows nothing and waits (seen while making C1's
  test file). Fix: `load_fight_words` counts the words it read and reports "this game's files are damaged" when
  the menu's own are missing. (C1's checksum makes this unreachable too.)
- [ ] **m10. The log page throws on a bad link** - `web/l/index.html` 196: `decodeURIComponent(location.hash...)`
  is outside the `try`. Fix: move it inside (the "couldn't be read" notice then shows).
- [ ] **m11. CI's release action is pinned by tag, with write access** - `.github/workflows/build.yml` 171:
  `softprops/action-gh-release@v2` in the job with `contents: write`. Fix: pin its commit hash.
- [ ] **m12. Compiler leads** - `src/game/play_fight.inc` 3240: `Ev::SmashesCrystal` not in the switch (handled at
  2780; add the case or a `default`); `src/game/play.cpp` 2742 `pm_line_point` unused; `src/game/walk.cpp` 385
  `memset` on `font::Font` (non-trivial type - `d->font = font::Font{}`); `src/engine/savegame.cpp` 203: a local
  `rec` shadows the parameter `rec` whose `rec[0xC9]` bounds the outer loop.
- [ ] **m13. `GameState::code` is used past its declared end** - `src/engine/ecl_vm.h` 66-78 (`code_of`,
  Treasures' bigger scripts): works with these compilers, undefined by the language. Fix: `uint8_t* code` to a
  block allocated beside the state, or the size as a template / constant per game.
- [ ] **m14. A new switch is a dozen hand edits** - Auto-Identify (v0.256.0) touched `settings.h`, `features.h`,
  `play.h`, `play.cpp`, `rules.*` and nine places in `viewer.cpp` (the enum, the name table, `comfort_built`,
  `comfort_bit`, `comfort_on`, `apply_options`, `toggle_comfort`, Original Games' save / clear / restore, the
  help). One missed = a switch that Original Games doesn't put back. Fix: one table row a switch (name, help,
  `Settings` member pointer, `Options` member pointer, default, cheat?) that those functions walk.
- [ ] **m15. Repeated code** - `savegame::read` / `names_in` and `write` / `names_out` (the 8 x 41 name block,
  `src/engine/savegame.cpp` 46-56 / 107-121 and 88-95 / 125-134); `exepack::read` / `write_copy` (the unpack loop
  twice, `src/engine/exepack.cpp`). Fix: one helper each.
- [ ] **m16. The S3's bounce buffer is one static block** - `src/hal/platform_esp32.cpp` 64 `bounce[2048]`:
  right while only the loop task (and the scan's big-stack task, which the loop waits for) reads the card; a
  second reader would corrupt reads. Fix: a comment + an assert on the task, or a mutex.

## Checked and found sound (no change wanted)

`dax` (index and RLE bounds), `exepack` (every copy bounded, the copy's header checked), `hlib` / `geo` (sizes
checked before use, `at()` on every square), `inflate` (the usual over-subscription and distance checks), the
script machine's memory map (each window bounded, the code room by `code_cap`), scripts' access to character
records (a fixed list of offsets), the x86 interpreter (all memory through a bounded bus, a step budget), the
allocations in `play.cpp` (every one checked), saves written to temporary names first, the log page (text only,
no HTML from the link), the workflow's inputs (passed by environment, pattern-checked).
