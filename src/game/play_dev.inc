// Developer Mode (Tom, 2026-11-30: "a hidden Developer Mode ... a tool to jump between areas and locations" - to
// check the maps without playing the whole game to get there). The PortMaster port and the Android app turn it on;
// the CYD boards don't. Turning it on saves the game into a hidden folder of its own (snapshot_now - the save's own
// files, nothing of the game's touched) and fences the game's save folder off (plat::write_fence: the platform
// refuses every write, removal or rename there - Save Current Game, Modify, Drop, Add Character's files ...); the
// game's Save says "No Saving In Developer Mode!". Turning it off loads the hidden save back (dev_restore): the game
// as it was. Included by play.cpp.

namespace {
// (the fence: the game's save folder, as the platform sees card paths)
void dev_fence(bool on)
{
    if (on && d) snprintf(plat::write_fence, sizeof plat::write_fence, "%s", d->save_dir);
    else plat::write_fence[0] = 0;
}
} // namespace

bool dev_active() { return dev; }

bool dev_ready() { return d && cheats_ready_in(); }

bool dev_begin(const char* dir)
{
    if (!dev_ready() || !snapshot_now(dir)) return false;
    dev = true;
    dev_fence(true);
    plat::log("[play] Developer Mode on (the game saved in %s, its save folder fenced)\n", dir);
    return true;
}

void dev_resume()
{
    dev = true;
    dev_fence(true);
}

void dev_end()
{
    dev = false;
    dev_no_fights = dev_walls = false;
    dev_fence(false);
}

bool dev_restore(const char* dir, pic::Canvas& c, const char** why)
{
    if (why) *why = nullptr;
    if (!d || !dir || !dir[0]) return false;
    if (screen == Screen::Title && title_run) end_title(c);
    // (anywhere but a fight or the camp: a script's words or menu waiting are let go - the load ends them)
    if (fg || camping) {
        if (why) *why = "The game can be put back once the fight or the camp is over.";
        return false;
    }
    // (the hidden save loaded as the party menu's Load and BEGIN Adventuring do it - its folders pointed at dir)
    char save_was[sizeof d->save_dir], cache_was[sizeof d->cache_dir];
    memcpy(save_was, d->save_dir, sizeof save_was);
    memcpy(cache_was, d->cache_dir, sizeof cache_was);
    snprintf(d->save_dir, sizeof d->save_dir, "%s", dir);
    snprintf(d->cache_dir, sizeof d->cache_dir, "%s", dir);
    load_where = load_secret = false;
    screen = Screen::PartyMenu;
    const bool ok = load_game('A') && !load_problem && pt->count > 0;
    memcpy(d->save_dir, save_was, sizeof save_was);
    memcpy(d->cache_dir, cache_was, sizeof cache_was);
    if (!ok) {
        draw_party_menu(c);
        if (why) *why = load_problem ? load_problem : "The hidden save couldn't be read.";
        return false;
    }
    begin_adventuring();
    plat::log("[play] Developer Mode: the game put back from %s\n", dir);
    return true;
}

int dev_maps(DevMap* out, int cap)
{
    if (!d || !out || cap <= 0) return 0;
    int n = 0;
    if (hl()) {
        // (the Dark Queen: ECL.GLB's scripts, as find_hl_maps reads them; geo_file 0xFF (cluebook::kGlb) - GEO.GLB's map of that id)
        plat::File f;
        if (!open_hl("ECL.GLB", f)) return 0;
        plat::FileSource src(f);
        hlib::Library lib;
        if (hlib::open(src, 0, src.size(), lib) == hlib::Status::Ok)
            for (int i = lib.first_item(); i < lib.count && n < cap; ++i) {
                uint32_t pos, len;
                if (!hlib::entry(src, lib, i, pos, len) || !len || len > d->gs.code_cap) continue;
                uint8_t* blk = static_cast<uint8_t*>(malloc(len));
                if (!blk) break;
                hlib::EntryReader r(src, pos, len);
                if (r.read(blk, len) == len) {
                    const ecl::MapLoad ml = ecl::find_map_load(blk, len, *d->prof->ecl_ops);
                    const int id = hlib::id_of(src, lib, i);
                    if (ml.has_geo() && id >= 0 && id <= 255)
                        out[n++] = DevMap{d->gs.game_area, static_cast<uint8_t>(id), 0xFF, ml.geo};
                }
                free(blk);
            }
        f.close();
        return n;
    }
    uint8_t* blk = static_cast<uint8_t*>(malloc(ecl::kCodeSize + 2));
    if (!blk) return 0;
    for (int k = 0; k <= 9 && n < cap; ++k) {
        char name[16];
        if (k) snprintf(name, sizeof name, "ECL%d.DAX", k);
        else snprintf(name, sizeof name, "ECL.DAX");
        plat::File f;
        if (!open_dax(name, f)) continue;
        const dax::Index& idx = d->idx;     // (not a 3 KB copy on the stack - nothing below reads another index)
        plat::FileSource src(f);
        for (int i = 0; i < idx.count && n < cap; ++i) {
            const dax::Entry& e = idx.entries[i];
            if (e.raw_size < 2 || e.raw_size > ecl::kCodeSize + 2) continue;
            if (dax::load_block(src, idx, e, blk) != e.raw_size) continue;
            const ecl::MapLoad ml = ecl::find_map_load(blk, e.raw_size, *d->prof->ecl_ops);
            if (!ml.has_geo() || ml.geo == 0) continue;
            DevMap& m = out[n++];
            // (a family's file holds two areas - Secret: the first of them; Gateway's common ECL.DAX: the area in hand)
            m.area = static_cast<uint8_t>(!k ? d->gs.game_area : blocks_across() ? 2 * k - 1 : k);
            m.script = e.id;
            m.geo_file = static_cast<uint8_t>(k);
            m.geo_block = ml.geo;
        }
        f.close();
    }
    free(blk);
    return n;
}

bool dev_jump(int area, int script, int x, int y, int dir)
{
    if (!dev || !cheats_ready_in()) return false;
    // (as the playsim's AREA / BLOCK start: the area set as a script's SAVE does, the block loaded as NEWECL)
    // (a script that won't load - the code review m8: the old area and script put back, and its code read
    // again, since a failed load may have written over it - the party stays where it was)
    const uint8_t was_area = d->gs.game_area, was_script = d->gs.script;
    const uint16_t was_7f12 = vm->get(0x7F12);
    d->gs.game_area = static_cast<uint8_t>(area);
    vm->set(0x7F12, static_cast<uint16_t>(area));
    d->gs.script = static_cast<uint8_t>(script);
    if (!host->load_script(d->gs.script, ecl::code_of(d->gs), &d->gs.code_len)) {
        d->gs.game_area = was_area;
        vm->set(0x7F12, was_7f12);
        d->gs.script = was_script;
        if (!host->load_script(d->gs.script, ecl::code_of(d->gs), &d->gs.code_len))
            log_error("Developer Mode: the script couldn't be loaded, nor the one before it - load a save.");
        plat::log("[play] Developer Mode: script %d of area %d didn't load - not moved\n", script, area);
        return false;
    }
    waiting = false;
    vm->init_script();
    run_entry(4, Then::NewFirst);
    return dev_move(x, y, dir);
}

bool dev_move(int x, int y, int dir)
{
    if (!dev || !d || !d->map.loaded || x < 0 || y < 0 || x >= d->map.w || y >= d->map.h) return false;
    d->gs.x = static_cast<uint8_t>(x);
    d->gs.y = static_cast<uint8_t>(y);
    d->gs.dir = static_cast<uint8_t>(dir & 6);
    after_move_redraw();
    plat::log("[play] Developer Mode: to %d,%d facing %d (area %d, script %d)\n", x, y, dir & 6, d->gs.game_area,
              d->gs.script);
    return true;
}

int dev_portals(DevPortal* out, int cap)
{
    if (!d || !out || cap <= 0) return 0;
    int tx, ty;
    map_portal(-1, -1, 0, &tx, &ty);    // (worked out now if not yet)
    int n = 0;
    for (int i = 0; i < d->n_portals && n < cap; ++i) {
        const Data::Portal& p = d->portal[i];
        out[n++] = DevPortal{p.x, p.y, p.dir, p.tx, p.ty, p.said};
    }
    return n;
}

bool dev_where(int* area, int* script)
{
    if (!d) return false;
    if (area) *area = d->gs.game_area;
    if (script) *script = d->gs.script;
    return true;
}

void dev_options(bool no_fights, bool through_walls)
{
    dev_no_fights = no_fights;
    dev_walls = through_walls;
}
