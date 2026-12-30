// Every Red Star mission runs on without a player and ends in the same state: a changed rule shows up here in seconds,
// not only in the autopilot. A change of the rules on purpose changes the numbers: take them from the message.
#include <array>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <string>

#include "assets/pak.h"
#include "game/world.h"
#include "re/test.h"
#include "support.h"

namespace {

// FNV-1a over the four bytes of each number.
void fold(uint32_t& hash, std::initializer_list<int> numbers) {
    for (const int number : numbers) {
        for (int byte = 0; byte < 4; ++byte) {
            hash ^= static_cast<uint32_t>(number) >> (8 * byte) & 0xFF;
            hash *= 16777619u;
        }
    }
}

uint32_t state(const rr::World& world) {
    uint32_t hash = 2166136261u;
    fold(hash, {world.ticks(), static_cast<int>(world.outcome()), world.losses()});
    for (int p = 0; p < rr::kPlayers; ++p) {
        const rr::MainBase& base = world.base(p);
        fold(hash, {world.funds(p), world.shots_fired(p), base.standing, base.stages, base.energy});
    }
    for (const rr::Robot& r : world.robots()) {
        fold(hash, {r.player, r.weapon, r.legs, r.dead, r.hp, r.heading, r.bonuses, static_cast<int>(r.x),
                    static_cast<int>(r.y)});
    }
    return hash;
}

// The robot the human orders at the start: the first head and the first chassis the mission offers.
void order_one(rr::World& world) {
    int weapon = 0, legs = 0;
    while (weapon < rr::kParts - 1 && !world.offers_weapon(weapon)) ++weapon;
    while (legs < rr::kParts - 1 && !world.offers_legs(legs)) ++legs;
    // Mission 12 gives the human no base, so there is nothing to order there.
    re::test::check(world.order(0, weapon, legs) == world.base(0).standing, "the human orders a robot at the base");
}

}  // namespace

RE_TEST_DATA(red_star_runs_the_same_without_a_player) {
    // Level 1 to 16, after 3000 ticks.
    constexpr std::array<uint32_t, 16> expected{0x47666E7A, 0x9DC813B2, 0x3CA3EA1B, 0xD750D156, 0xF456A02D, 0xDDD16E3C,
                                                0x38240F57, 0x2C12BB45, 0xEF59FA8A, 0x79E7DE2C, 0x87AA7EB5, 0x16B4EB3B,
                                                0x10E056DC, 0x24FA1B17, 0xD202F46E, 0x4FF6D5B3};
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    std::string differs;
    for (int level = 1; level <= static_cast<int>(expected.size()); ++level) {
        rr::World world(paks, 0, level);
        order_one(world);
        for (int i = 0; i < 3000; ++i) world.tick();
        const uint32_t found = state(world), wanted = expected[static_cast<size_t>(level - 1)];
        std::printf("level %2d: 0x%08X\n", level, found);
        if (found != wanted) {
            char line[64];
            std::snprintf(line, sizeof line, " level %d expected 0x%08X found 0x%08X;", level, wanted, found);
            differs += line;
        }
    }
    re::test::check(differs.empty(), "the missions run as before:" + differs);
}
