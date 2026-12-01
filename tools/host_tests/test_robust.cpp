// What the code review of 2026-12-01 found (docs/CODE_REVIEW_TODO.md), each fix checked here so it can't come back:
//   monster - a monster's change past its list, with memory short: room asked for, the change kept, or counted
//             as lost (M2)
// Built with -DCYD_TEST_HOOKS (the engine's test hooks: a record's allocation made to fail).
#include <cstdio>
#include <cstring>
#include "engine/combat.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static int room_asked = 0;
static bool room_ok = true;
static bool need_room(unsigned) { ++room_asked; return room_ok; }

static void test_monster_writes()
{
    static uint8_t base[party::kRecordSize] = {};
    for (int pass = 0; pass < 3; ++pass) {
        combat::Monster m;
        m.base = base;
        for (int k = 0; k < combat::kMonsterChanges; ++k) m.set(0x10 + k, 7);      // (the list full)
        CHECK(m.own == nullptr);
        combat::g_lost_writes = 0;
        room_asked = 0;
        combat::g_need_room = pass == 2 ? nullptr : need_room;
        room_ok = pass == 0;
        // pass 0: the first try fails, room is made, the second works; pass 1: no room - lost and counted;
        // pass 2: no hook - lost and counted
        combat::g_fail_whole = pass == 0 ? 1 : 2;
        m.set(0x1A4, 1);
        if (pass == 0) {
            CHECK(room_asked == 1);
            CHECK(m.own != nullptr);
            CHECK(m.get(0x1A4) == 1);
            CHECK(m.get(0x10) == 7);                    // (the list's changes carried into the record)
            CHECK(combat::g_lost_writes == 0);
        } else {
            CHECK(room_asked == (pass == 1 ? 1 : 0));
            CHECK(m.own == nullptr);
            CHECK(combat::g_lost_writes == 1);
        }
        combat::g_fail_whole = 0;
        m.release();
    }
    combat::g_need_room = nullptr;
}

int main(int argc, char** argv)
{
    const char* only = argc > 1 ? argv[1] : "";
    if (!*only || !strcmp(only, "monster")) test_monster_writes();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all robustness checks passed\n");
    return 0;
}
