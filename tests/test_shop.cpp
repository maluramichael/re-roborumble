// The rest of the professor's shop: what the base upgrades and secret inventions do in a mission, buying them by input
// through the talk, and the slot machine that haggles over the price.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/bandit.h"
#include "game/menu.h"
#include "game/save.h"
#include "game/world.h"
#include "gfx/png.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kOther = 1, kRockets = 1, kNoHead = rr::kForceField;  // a head that fires nothing; a lone one, at least
constexpr int kTough = 11;                                          // the spider, the walking chassis that takes most
constexpr rr::Tile kHere{17, 12};                                   // open ground to the east
constexpr int kQuiet = 8;  // a mission whose computer has no robots of its own to get in the way

rr::PakSet game_paks(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

rr::Purchases upgrade(rr::Upgrade which) {
    return {0, 1u << which, 0};
}

rr::Purchases invention(rr::Invention which) {
    return {0, 0, 1u << which};
}

rr::Tile east(rr::Tile from, int cells) {
    return {from.x + cells, from.y};
}

void run(rr::World& world, int ticks) {
    for (int t = 0; t < ticks; ++t) world.tick();
}

// Rocket robots of `attacker` around the base of `victim` until it has lost a stage and its waves are on the way.
bool blow_a_stage(rr::World& world, int attacker, int victim) {
    const rr::Tile at = world.base(victim).at;
    const int sx = at.x > world.grid().width / 2 ? -1 : 1, sy = at.y > world.grid().height / 2 ? -1 : 1;
    for (const rr::Tile d : {rr::Tile{3, 0}, {3, 1}, {0, 3}, {1, 3}, {3, 2}, {2, 3}}) {
        const size_t robot =
            world.place(attacker, kRockets, kTough, {at.x + sx * d.x, at.y + sy * d.y}, rr::kShieldBooster);
        world.move(robot, at);
    }
    for (int t = 0; t < 8000 && world.base(victim).stages == 3; ++t) world.tick();
    return world.base(victim).stages == 2;
}

// How many cells east and south of the own base its waves still reach a robot.
int wave_reach(const rr::PakSet& paks, const rr::Purchases& bought) {
    rr::World world(paks, 0, 1, bought);
    if (!blow_a_stage(world, kOther, 0)) return -1;
    const rr::Tile at = world.base(0).at;
    std::vector<std::pair<size_t, int>> observers;
    const int sx = at.x > world.grid().width / 2 ? -1 : 1;
    for (int d = 3; d < 20; ++d) observers.emplace_back(world.place(kOther, kNoHead, 0, {at.x + sx * d, at.y}), d);
    run(world, 400);
    int reach = 0;
    for (const auto& [robot, d] : observers)
        if (world.robots()[robot].dead) reach = std::max(reach, d);
    return reach;
}

// What the first hit of a wave of the own base takes from an enemy.
int wave_damage(const rr::PakSet& paks, const rr::Purchases& bought) {
    rr::World world(paks, 0, 1, bought);
    if (!blow_a_stage(world, kOther, 0)) return -1;
    const rr::Tile at = world.base(0).at;
    const size_t struck = world.place(kOther, kNoHead, 0, {at.x + 4, at.y + 4});
    for (int t = 0; t < 400 && world.robots()[struck].hp == world.robots()[struck].max_hp; ++t) world.tick();
    return world.robots()[struck].max_hp - world.robots()[struck].hp;
}

// Own chain gun robots around `enemy` until it is destroyed.
void destroy(rr::World& world, size_t enemy) {
    for (const rr::Tile d : {rr::Tile{-2, 0}, {0, 2}, {0, -2}, {2, 0}, {-2, -2}, {2, 2}}) {
        if (world.robots()[enemy].dead) break;
        const rr::Robot& r = world.robots()[enemy];
        world.place(0, 0, kTough, {static_cast<int>(r.x) / 200 + d.x, static_cast<int>(r.y) / 200 + d.y});
        for (int t = 0; t < 400 && !world.robots()[enemy].dead; ++t) world.tick();
    }
    check(world.robots()[enemy].dead, "the enemy is destroyed");
}

// An own robot an enemy chain gun robot has hit; others then destroy the enemy.
size_t shot_at(rr::World& world, rr::Tile here) {
    const size_t own = world.place(0, kNoHead, kTough, here);
    const size_t enemy = world.place(kOther, 0, 6, east(here, 2));
    for (int t = 0; t < 1000 && world.robots()[own].hp > world.robots()[own].max_hp - 40; ++t) world.tick();
    destroy(world, enemy);
    run(world, 100);
    return own;
}

}  // namespace

RE_TEST_DATA(upgrade_faster_production_takes_nine_tenths_of_the_time) {
    const rr::PakSet paks = game_paks(game_dir);
    const auto built_after = [&](const rr::Purchases& bought) {
        rr::World world(paks, 0, 1, bought);
        const size_t before = world.robots().size();
        check(world.order(0, 0, 0), "ordered");
        int t = 0;
        while (world.robots().size() == before && t < 5000) world.tick(), ++t;
        return t;
    };
    const int plain = built_after({}), fast = built_after(upgrade(rr::kFasterProduction));
    check(fast < plain && std::abs(fast - plain * 9 / 10) <= 20,
          std::to_string(fast) + " against " + std::to_string(plain));
}

RE_TEST_DATA(the_computer_builds_faster_in_missions_10_14_and_15) {
    const rr::PakSet paks = game_paks(game_dir);
    constexpr int kPrice = 250, kTicks = 330;
    for (int level = 1; level <= 16; ++level) {
        const rr::World world(paks, 0, level), upgraded(paks, 0, level, upgrade(rr::kFasterProduction));
        const int computer = level == 10 ? 110 : level == 14 || level == 15 ? 198 : kTicks;
        const std::string mission = "mission " + std::to_string(level);
        check(world.build_time(0, kPrice) == kTicks, mission + ": the player");
        check(upgraded.build_time(0, kPrice) == 297, mission + ": the player with the upgrade");
        for (int player = 1; player < rr::kPlayers; ++player)
            check(world.build_time(player, kPrice) == computer && upgraded.build_time(player, kPrice) == computer,
                  mission + ": player " + std::to_string(player));
    }
}

RE_TEST_DATA(upgrade_cheaper_production_is_a_tenth_off_for_both_sides) {
    const rr::PakSet paks = game_paks(game_dir);
    rr::World plain(paks, 0, 1), cheap(paks, 0, 1, upgrade(rr::kCheaperProduction));
    const int price = plain.cost(0, 0, -1) * 9 / 10, before = cheap.funds(0);
    check(cheap.cost(0, 0, -1) == price, "one price for either side");
    check(cheap.order(0, 0, 0) && before - cheap.funds(0) == price, "paid");
}

RE_TEST_DATA(upgrade_base_energy_gives_the_own_base_a_tenth_more) {
    const rr::PakSet paks = game_paks(game_dir);
    rr::World world(paks, 0, 1, upgrade(rr::kBaseEnergy));
    check(world.base(0).energy == 1320 && world.full_energy(0) == 1320, "the own one");
    check(world.base(kOther).energy == 1200 && world.full_energy(kOther) == 1200, "not the other");
}

RE_TEST_DATA(upgrade_regeneration_heals_a_base_left_alone) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const bool bought : {false, true}) {
        rr::World world(paks, 0, 1, bought ? upgrade(rr::kRegeneration) : rr::Purchases{});
        const rr::Tile at = world.base(0).at;
        const size_t enemy = world.place(kOther, 0, 0, {at.x + 3, at.y});
        world.move(enemy, at);
        for (int t = 0; t < 2000 && world.base(0).energy == 1200; ++t) world.tick();
        destroy(world, enemy);
        run(world, 100);
        const int hurt = world.base(0).energy;
        check(hurt < 1200, "hit");
        run(world, 1500);
        check(world.base(0).energy == hurt, "not before 1800 ticks have passed");
        run(world, 1500);
        check(bought ? world.base(0).energy > hurt : world.base(0).energy == hurt,
              std::to_string(hurt) + " then " + std::to_string(world.base(0).energy));
    }
}

// rr_soft.exe 0x41e194 compares the mission, counted from 0, with 13.
RE_TEST_DATA(the_computer_base_of_mission_14_regenerates) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const int mission : {13, 14}) {
        rr::World world(paks, 0, mission);
        const rr::Tile at = world.base(1).at;
        const size_t own = world.place(0, 0, 0, {at.x - 3, at.y}, rr::kShieldBooster);
        world.move(own, at);
        for (int t = 0; t < 3000 && world.base(1).energy == 1200; ++t) world.tick();
        const int hurt = world.base(1).energy;
        check(hurt < 1200 && world.base(1).stages == 3, "hit in mission " + std::to_string(mission));
        world.move(own, {at.x - 12, at.y});
        run(world, 4000);
        check(mission == 14 ? world.base(1).energy > hurt : world.base(1).energy == hurt,
              "mission " + std::to_string(mission) + ": " + std::to_string(hurt) + " then " +
                  std::to_string(world.base(1).energy));
    }
}

RE_TEST_DATA(upgrade_stronger_explosion_hits_three_tenths_harder) {
    const rr::PakSet paks = game_paks(game_dir);
    const int plain = wave_damage(paks, {}), strong = wave_damage(paks, upgrade(rr::kStrongerBlast));
    check(plain > 0 && strong == (plain * 13 + 5) / 10, std::to_string(plain) + " and " + std::to_string(strong));
}

RE_TEST_DATA(upgrade_wider_explosion_reaches_farther) {
    const rr::PakSet paks = game_paks(game_dir);
    const int plain = wave_reach(paks, {}), wide = wave_reach(paks, upgrade(rr::kWiderBlast));
    check(plain > 0 && wide > plain, std::to_string(plain) + " and " + std::to_string(wide) + " cells");
}

RE_TEST_DATA(upgrade_healing_explosion_restores_own_robots) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const bool bought : {false, true}) {
        rr::World world(paks, 0, kQuiet, bought ? upgrade(rr::kHealingBlast) : rr::Purchases{});
        const rr::Tile at = world.base(0).at;
        const size_t own = shot_at(world, {at.x - 3, at.y + 3});
        const int hurt = world.robots()[own].hp;
        check(hurt < world.robots()[own].max_hp && !world.robots()[own].dead, "damaged");
        check(blow_a_stage(world, kOther, 0), "a stage blows");
        run(world, 300);
        const rr::Robot& r = world.robots()[own];
        check(!r.dead && r.hp == (bought ? r.max_hp : hurt), "hp " + std::to_string(r.hp));
    }
}

// The enemy's waves leave 10 points and take them a tick later, as the original does.
RE_TEST_DATA(upgrade_sparing_explosion_leaves_ten_points_for_one_tick) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const bool bought : {false, true}) {
        rr::World world(paks, 0, 9, bought ? upgrade(rr::kSparingBlast) : rr::Purchases{});  // 9 has a base to attack
        check(blow_a_stage(world, 0, kOther), "a stage of the computer's base blows");
        const rr::Tile at = world.base(kOther).at;
        const size_t own = world.place(0, kNoHead, 0, {at.x - 4, at.y - 4}, rr::kCloakBooster);
        bool ten = false;
        for (int t = 0; t < 400; ++t) {
            world.tick();
            ten |= world.robots()[own].hp == 10;
        }
        check(world.robots()[own].dead && ten == bought, bought ? "10 points first" : "gone at once");
    }
}

RE_TEST_DATA(invention_weakest_first_aims_at_the_weakest_enemy) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const bool bought : {false, true}) {
        rr::World world(paks, 0, 1, bought ? invention(rr::kWeakestFirst) : rr::Purchases{});
        const size_t own = world.place(0, 0, 0, kHere);
        const size_t closer = world.place(kOther, kNoHead, 0, east(kHere, 2));
        const size_t weak = world.place(kOther, kNoHead, 4, east(kHere, 4));  // fewer points than two legs
        run(world, 40);
        check(world.robots()[own].aim == static_cast<int>(bought ? weak : closer),
              bought ? "the weak" : "the near one");
    }
}

RE_TEST_DATA(invention_shield_keeps_a_new_robot_unhurt) {
    const rr::PakSet paks = game_paks(game_dir);
    rr::World world(paks, 0, 1, invention(rr::kShieldedStart));
    const size_t own = world.place(0, kNoHead, 0, kHere);
    const size_t enemy = world.place(kOther, 0, 0, east(kHere, 2));
    run(world, 300);
    check(world.shots_fired(kOther) > 0 && world.robots()[own].hp == world.robots()[own].max_hp, "unhurt 300 ticks");
    run(world, 100);
    check(world.robots()[own].hp < world.robots()[own].max_hp, "then hurt like any");
    check(world.robots()[enemy].shield == 0, "only the player's");
}

RE_TEST_DATA(invention_self_repair_heals_a_robot_left_alone) {
    const rr::PakSet paks = game_paks(game_dir);
    for (const bool bought : {false, true}) {
        rr::World world(paks, 0, kQuiet, bought ? invention(rr::kSelfRepair) : rr::Purchases{});
        const rr::Tile at = world.base(0).at;
        const size_t own = shot_at(world, {at.x - 3, at.y + 3});
        const int hurt = world.robots()[own].hp;
        check(hurt < world.robots()[own].max_hp, "damaged");
        run(world, 1000);
        check(world.robots()[own].hp == hurt, "not yet");
        run(world, 1000);
        const rr::Robot& r = world.robots()[own];
        check(r.hp == (bought ? r.max_hp : hurt), "hp " + std::to_string(r.hp));
    }
}

RE_TEST(slot_machine_counts_alike_and_runs_twice) {
    using rr::bandit_score;
    check(bandit_score({0, 3, 4}, 3).result == 10 && !bandit_score({0, 3, 4}, 3).doubled, "-5 +5 +10");
    check(bandit_score({5, 5, 5}, 3).result == 90, "three times +15");
    check(bandit_score({2, 0, 1}, 3).result == -60, "-5, -10 and -15");
    check(bandit_score({5, 3, 4}, 3).result == 60, "+5, +10 and +15");
    check(bandit_score({1, 1, 0}, 2).result == -20, "two reels");
    check(bandit_score({0, 6, 7}, 3).result == rr::BanditScore::kFree, "the thumb up ends it");
    check(bandit_score({7, 6, 0}, 1).result == rr::BanditScore::kRefused, "so does the thumb down");
    std::array<int, 8> places{};
    for (const int icon : rr::kBanditStrip) ++places[icon];
    check(places == std::array<int, 8>{8, 4, 4, 5, 2, 4, 1, 2}, "the odds of rr_soft.exe");
}

namespace {

constexpr int kRich = 100000000;

// A campaign with `money`, saved in the third slot.
std::wstring saved_campaign(const wchar_t* name, int money) {
    const std::wstring folder = rr::test::temp_folder(name);
    for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
        rr::test::remove_file(folder + L"/rr-save" + std::to_wstring(slot) + L".txt");
    check(rr::write_save(folder, 3, {"rich", 0, money, {{"CURRENT_LEVEL", 1}}}), "written");
    return folder;
}

// Clicks bubbles away until there are answers to choose from, or nothing.
void skip(rr::Menu& menu) {
    for (int i = 0; i < 12 && menu.talk().shown && menu.talk().choices.size() < 2; ++i) menu.key(re::kVkSpace);
}

// Chooses the answer that leads to `target`, with the keys.
bool pick(rr::Menu& menu, const std::string& target) {
    skip(menu);
    int enabled = 0;
    for (const rr::Choice& choice : menu.talk().choices) {
        if (choice.target == target) {
            if (choice.disabled) return false;
            for (int i = 0; i <= enabled; ++i) menu.key(re::kVkDown);
            menu.key(re::kVkReturn);
            return true;
        }
        enabled += !choice.disabled;
    }
    return false;
}

// From the start of the program over the loaded game to the professor's offers.
bool to_the_professor(rr::Menu& menu) {
    for (int i = 0; i < 8; ++i) menu.click(320, 440);
    menu.click(530, 130);
    menu.click(360, 435);  // the robot
    menu.click(200, 250);
    menu.click(300, 120);  // load
    menu.click(300, 165);
    if (menu.money() == 0) return false;
    menu.click(297, 437);  // the professor
    skip(menu);
    return menu.talk().choices.size() == 4;
}

std::string said(const rr::Menu& menu) {
    std::string all;
    for (const rr::Choice& choice : menu.talk().choices)
        for (const std::string& line : choice.lines) all += line + " ";
    return all;
}

void shot(rr::Menu& menu, const wchar_t* name) {
    const std::wstring folder = rr::test::exe_folder() + L"/shop-shots";
    rr::test::make_folder(folder);
    check(rr::write_png(folder + L"/" + name + L".png", menu.picture()), "picture written");
}

// Lets the machine run: a picture every 60th of a second.
void frames(rr::Menu& menu, int count) {
    for (int i = 0; i < count; ++i) menu.tick(17);
}

}  // namespace

RE_TEST_DATA(shop_upgrade_and_invention_are_bought_by_input_and_survive_the_saved_game) {
    const rr::PakSet paks = game_paks(game_dir);
    const std::wstring folder = saved_campaign(L"rr-shop", kRich);
    rr::Menu menu(paks, folder);
    if (!to_the_professor(menu)) return check(false, "the professor offers");

    // "a base upgrade": every first of a pair is on offer.
    check(pick(menu, "P_inventions_base"), "asked for an upgrade");
    skip(menu);
    check(menu.talk().choices.size() == 5, "four upgrades and the way back");
    shot(menu, L"upgrades");
    check(pick(menu, "buy_base_upgrade_4"), "the stronger explosion");
    skip(menu);
    check(said(menu).find("Verhandeln") != std::string::npos, "he names a price and waits");
    check(pick(menu, "P_price_accepted"), "agreed");
    check(menu.money() == kRich - 2000000 && menu.purchases().upgrades == 1u << 4, "paid and owned");
    check(pick(menu, "P_inventions_base"), "asked again");
    skip(menu);
    check(menu.talk().choices.size() == 6, "the second of the pair is offered now");
    check(!pick(menu, "buy_base_upgrade_4"), "the first is not sold twice");
    check(pick(menu, "P_inventions"), "let it be");

    // "surprise me": the first invention he has not sold.
    for (int i = 0; i < 3; ++i) {
        check(pick(menu, "P_inventions_secret"), "asked for an invention");
        skip(menu);
        check(pick(menu, "P_price_accepted"), "agreed to invention " + std::to_string(i + 1));
        check(menu.purchases().inventions == (2u << i) - 1, "owned");
        skip(menu);  // he presents it, then the receipt
        check(menu.banner().find("geheime Erfindung") != std::string::npos, "a receipt: " + menu.banner());
        menu.click(200, 250);
    }
    check(menu.money() == kRich - 24000000, "9, 9 and 4 million, paid " + std::to_string(kRich - menu.money()));
    check(pick(menu, "P_inventions_secret"), "asked a fourth time");
    check(said(menu).find("Keine neuen Ideen") != std::string::npos, "he has none left");

    // Saved where the robot offers it, after a won mission; loaded by a new start.
    menu.won(rr::Report{});
    skip(menu);
    check(pick(menu, "save"), "save the game");
    check(pick(menu, "save_slot_1"), "into the first slot");
    menu.type('s');
    menu.key(re::kVkReturn);
    const auto saved = rr::read_save(folder, 1);
    check(saved && saved->variables.at("UPGRADES") == 1 << 4 && saved->variables.at("INVENTIONS") == 7, "in the file");
    rr::Menu again(paks, folder);
    for (int i = 0; i < 8; ++i) again.click(320, 440);
    again.click(530, 130);
    again.click(360, 435);
    skip(again);
    check(pick(again, "load") && pick(again, "load_slot_1"), "loaded");
    check(again.purchases().upgrades == 1u << 4 && again.purchases().inventions == 7, "still owned");
}

RE_TEST_DATA(shop_slot_machine_changes_the_price) {
    const rr::PakSet paks = game_paks(game_dir);
    constexpr int kPrice = 2000000;
    std::vector<int> results;
    for (unsigned seed = 1; seed <= 24; ++seed) {
        std::srand(seed);
        rr::Menu menu(paks, saved_campaign(L"rr-bandit", kRich));
        if (!to_the_professor(menu)) return check(false, "the professor offers");
        check(pick(menu, "P_inventions_base"), "an upgrade");
        skip(menu);
        check(pick(menu, "buy_base_upgrade_4"), "the stronger explosion");
        skip(menu);
        check(pick(menu, "P_price_negotiate"), "let us haggle");
        if (!menu.bandit()) return check(false, "the machine comes");
        frames(menu, 60);
        check(menu.bandit()->ready(), "it has slid in");
        const int places = menu.bandit()->icons()[0] + menu.bandit()->icons()[1];
        if (seed == 1) shot(menu, L"bandit-spinning");
        // The button for the first press, space for the others.
        menu.click(180 + 320 + 5, 158 + 5);
        // A thumb ends it at once, and a press after the end closes the machine.
        for (int press = 0; press < 2; ++press) {
            frames(menu, 7 + static_cast<int>(seed) % 5);
            const int so_far = menu.bandit()->result();
            if (so_far == rr::BanditScore::kFree || so_far == rr::BanditScore::kRefused) break;
            menu.key(re::kVkSpace);
        }
        frames(menu, 2);
        if (!menu.bandit()) return check(false, "it stays for a while");
        const int result = menu.bandit()->result();
        const std::array<int, 3> icons = menu.bandit()->icons();
        frames(menu, 30);
        check(menu.bandit()->icons() == icons, "the reels stand, " + std::to_string(places));
        if (seed == 1) shot(menu, L"bandit-stopped");
        frames(menu, 260);
        if (menu.bandit()) return check(false, "it slides out again after 3 seconds");
        results.push_back(result);

        if (result == rr::BanditScore::kRefused) {
            menu.key(re::kVkSpace);
            skip(menu);
            check(menu.money() == kRich && menu.purchases().upgrades == 0, "no sale");
            continue;
        }
        const int paid = result == rr::BanditScore::kFree ? 0 : kPrice + kPrice / 100 * result;
        menu.key(re::kVkSpace);  // what he says to it
        check(menu.money() == kRich - paid && menu.purchases().upgrades == 1u << 4,
              std::to_string(result) + ": paid " + std::to_string(kRich - menu.money()));
        check(menu.banner().find("2 000 000") != std::string::npos && !menu.talk().shown, "a notice: " + menu.banner());
        if (seed == 1) shot(menu, L"banner");
        menu.click(200, 250);
        check(menu.banner().empty() && menu.talk().choices.size() == 4, "back to the offers");
    }
    std::sort(results.begin(), results.end());
    results.erase(std::unique(results.begin(), results.end()), results.end());
    check(results.size() > 3, "different outcomes");
}
