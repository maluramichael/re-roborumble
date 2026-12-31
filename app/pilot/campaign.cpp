// The missions of the campaign one after the other, saved and loaded between them as a player does it.
#include <cstring>
#include <string>
#include <vector>

#include "game/save.h"
#include "pilot.h"
#include "re/file.h"
#include "strategies.h"

namespace rr::pilot {
namespace {

// The step shown over mission `level` of Red Star: its number and what the pilot is up to.
std::string plan(int level) {
    constexpr const char* kPlans[] = {"Chain guns after the nearest enemy",
                                      "Rocket launchers, wave on wave",
                                      "Straight at the base",
                                      "Ambush the convoy, spare the carrier",
                                      "Across the water on the fans",
                                      "The falling base clears the field",
                                      "The third base, then through the gate",
                                      "Meet the squads at home",
                                      "Fetch the alien bonuses, hold the ring",
                                      "Amphibians across the deep water",
                                      "Shut in the cubes, take their bases",
                                      "Corner the jet cars with force fields",
                                      "Cross the rails behind the cars",
                                      "Nukes across the moat",
                                      "Snails strike the base first",
                                      "Aliens open the way to the super weapon"};
    return "Mission " + std::to_string(level) + "\nof 16\n" + kPlans[level - 1];
}

// Skips the film, or watches the rest of it.
void end_film(Player& player, const std::string& name) {
    if (!player.watch.whole_films) return player.press(re::kVkEscape);
    while (player.game.films() && player.game.films()->name() == name) player.frames(1);
    player.frames(1);  // as the key press does: the mission behind the film starts on the same frame either way
}

// A lost try of a mission is not for a recording: it has each try played unseen first, on a game of its own, and the
// one that wins once more for the picture. The game is deterministic, so that goes the same way. True without a
// rehearsal.
bool worth_showing(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch, const std::string& folder,
                   const std::function<bool(Player&)>& play) {
    if (!watch.rehearse) return true;
    watch.rehearse(true);
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, {}, watch};
    const bool won = play(player);
    watch.rehearse(false);
    return won;
}

}  // namespace

void tell(const Watch& watch, int level, const rr::World& world) {
    watch.say("mission " + std::to_string(level) + ": " + std::to_string(world.ticks()) + " ticks, " +
              std::to_string(world.losses()) + " lost, " + std::to_string(int(world.outcome())));
}

// Saves into the third slot when the advisor asks, after a mission that is won.
void save_won_mission(Player& player, const char* name) {
    player.press(kEnterKey);
    player.doors();
    player.click(200, 250);
    player.click(300, 142);  // save
    player.click(200, 250);
    player.click(300, 155);
    for (const char c : std::string(name)) player.send(rr::Event::Type::kChar, 0, 0, c);
    player.press(kEnterKey);
}

// The professor before a mission: base upgrades out of his list, one after the other, found by their words. He offers
// the second of a pair only once the first is bought.
void buy_upgrades(Player& player, const std::vector<const char*>& wanted) {
    player.click(297, 437);  // the professor
    // His greeting: that of Red Star takes five clicks, that of Terraflux before mission 4 one.
    for (int i = 0; i < 5 && player.game.menu().talk().choices.size() != 4; ++i) player.click(200, 100);
    // The question over his four answers has two lines, for Terraflux one.
    const int up = player.game.menu().side() == kTerraflux ? 20 : 0;
    for (const char* words : wanted) {
        // An invention ("I:") is not picked from a list: he sells the next one he has.
        if (std::strncmp(words, "I:", 2) == 0) {
            const int money = player.game.menu().money();
            player.click(320, 170 - up);
            player.click(200, 100);
            player.click(320, 120);  // agreed
            player.watch.claim(player.game.menu().money() < money, std::string("paid: ") + words);
            for (int i = 0; i < 3; ++i) player.click(200, 100);
            player.click(200, 250);  // the receipt
            player.click(200, 100);
            continue;
        }
        const bool booster = std::strncmp(words, "B:", 2) == 0;
        if (booster) words += 2;
        player.click(320, (booster ? 120 : 145) - up);  // a booster, or a base upgrade
        player.click(200, 100);
        int y = 72;
        bool listed = false;
        for (const rr::Choice& choice : player.game.menu().talk().choices) {
            listed = !choice.lines.empty() && choice.lines.front().find(words) != std::string::npos;
            if (listed) break;
            y += 24 + (static_cast<int>(choice.lines.size()) - 1) * 22;
        }
        player.watch.claim(listed, std::string("on his list: ") + words);
        const int before = player.game.menu().money();
        player.click(320, y);  // he names the price
        player.click(200, 100);
        player.click(320, 120);  // agreed
        player.watch.claim(player.game.menu().money() < before, std::string("paid: ") + words);
        player.click(200, 100);
    }
    player.click(320, 193 - up);  // "never mind"
}

// Goes down with the keys to the answer that says `words` and takes it, once there are answers to choose from.
bool choose(Player& player, const char* words) {
    for (int i = 0; i < 16 && player.game.menu().talk().choices.size() < 2; ++i)
        player.click(200, player.game.menu().banner().empty() ? 100 : 250);
    int down = 0;
    for (const rr::Choice& choice : player.game.menu().talk().choices) {
        down += !choice.disabled;
        if (choice.disabled || choice.lines.empty() || choice.lines.front().find(words) == std::string::npos) continue;
        for (int i = 0; i < down; ++i) player.press(re::kVkDown);
        player.press(kReturn);
        return true;
    }
    return false;
}

// A new start of the program: the saved game in the third slot, the briefing and the mission.
bool load_and_start(Player& player, int level, const std::vector<const char*>& shopping, int side) {
    if (side == kRedStar) player.watch.now(plan(level));
    for (int i = 0; i < 8; ++i) player.click(320, 440);
    player.choose_side(side);
    player.click(360, 435);
    player.click(200, 250);
    player.click(300, 120);  // load
    player.click(300, 165);
    player.doors();
    player.watch.claim(player.game.menu().level() == level && player.says("Mission"), "loaded");
    if (!shopping.empty()) {
        buy_upgrades(player, shopping);
        player.click(116, 437);  // the representative
    }
    player.click(300, 142);  // the briefing: her base, the other one, destroy it
    for (int i = 0; i < 6 && player.game.menu().talk().choices.size() < 2; ++i) player.click(200, 250);
    player.click(300, 165);  // start
    player.click(200, 250);
    player.doors();
    return player.game.mission() && player.game.mission()->world();
}

// A new campaign: mission 1 and 2 won by fighting, saved after each.
bool save_after_the_second_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots) {
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        watch.now(plan(1));
        if (!win_first_mission(player)) return false;
        save_won_mission(player, "ab");
        watch.claim(rr::read_save(folder, 3).has_value(), "the campaign is saved after mission 1");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 2)) return false;
    player.shot("m2-start");
    overrun(player, 700);
    const rr::World& world = *game.mission()->world();
    tell(watch, 2, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m2-won");
    save_won_mission(player, "cd");
    const auto saved = rr::read_save(folder, 3);
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == 3, "the debriefing of the advisor");
    player.shot("m2-report");
    return saved && saved->variables.at("CURRENT_LEVEL") == 3;
}

// ... and mission 3, saved: mission 4 is next.
bool save_after_the_third_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots) {
    if (!save_after_the_second_mission(paks, renderer, watch, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 3)) return false;
    player.shot("m3-start");
    // Its erasers sit on the defense bonuses and take a fifth: the army does not turn to them, it goes for the base.
    overrun(player, 0);
    const rr::World& world = *game.mission()->world();
    tell(watch, 3, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m3-won");
    save_won_mission(player, "ef");
    watch.claim(player.says("Verlorene Robos") && game.menu().level() == 4, "the debriefing of the advisor");
    return game.menu().level() == 4;
}

// ... and mission 4, saved: mission 5 is next. The fight wins about one start in three: the mine spreaders need no
// line of sight and now and then mine the carrier of the prototype. A lost try is loaded again, as in mission 15.
bool save_after_the_fourth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots) {
    if (!save_after_the_third_mission(paks, renderer, watch, folder, shots)) return false;
    bool won = false;
    for (int attempt = 0; attempt < 12 && !won; ++attempt) {
        const auto play = [&](Player& player) {
            if (!load_and_start(player, 4)) return false;
            player.shot("m4-start");
            for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
            player.frames(attempt * 37);
            ambush(player);
            const rr::World& world = *player.game.mission()->world();
            tell(watch, 4, world);
            return world.outcome() == rr::Outcome::kWon;
        };
        if (!worth_showing(paks, renderer, watch, folder, play)) continue;
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        if (!play(player)) continue;
        player.shot("m4-won");
        save_won_mission(player, "gh");
        watch.claim(player.says("Verlorene Robos") && game.menu().level() == 5, "the debriefing of the advisor");
        won = game.menu().level() == 5;
    }
    watch.claim(won, "won by fighting within twelve tries, the next mission is up");
    return won;
}

// Mission 5: two legs do not get through the water between the bases. A robot walks against the fans over the switch,
// which keeps them blowing; rocket launchers step into the lane south of the western fan and are blown across. Over
// there they take the buzzers one by one, then the base.
void ride_the_wind(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr rr::Tile kSwitch{22, 33}, kLane[] = {{6, 28}, {5, 28}};
    int keeper = -1;
    for (int round = 0; round < 30000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(rr::kRockets, rr::kFourLegs);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);   // the rocket launcher
            player.click(490, 150);  // four legs
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        if (keeper >= 0 && pilot.world().robots()[keeper].dead) keeper = -1;
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        std::vector<size_t> waiting;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const int x = static_cast<int>(r.x) / 200, y = static_cast<int>(r.y) / 200;
            if (static_cast<int>(i) == keeper) continue;
            if (y <= 11) {
                int enemy = -1;
                float best = 1e12f;
                for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                    const rr::Robot& other = pilot.world().robots()[e];
                    if (other.dead || other.player == 0) continue;
                    const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                    if (apart < best) best = apart, enemy = static_cast<int>(e);
                }
                if (enemy >= 0 ? r.order != enemy : pilot.world().base(1).standing && r.siege != 1)
                    wanted[enemy].push_back(i);
            } else if (y >= 28 && keeper < 0) {
                keeper = static_cast<int>(i);
            } else if (y >= 28 && r.next < 0 && !(y == 28 && (x == 5 || x == 6))) {
                waiting.push_back(i);
            }
        }
        if (keeper >= 0) {
            // The fans push it south, off the switch: it steps against them.
            const bool drifted = pilot.world().robots()[keeper].y > (kSwitch.y * 200.0f) + 130;
            pilot.select({static_cast<size_t>(keeper)});
            pilot.click_cell(drifted ? rr::Tile{kSwitch.x, kSwitch.y - 1} : kSwitch);
        }
        size_t next = 0;
        for (const rr::Tile slot : kLane) {
            bool taken = false;
            for (const size_t i : pilot.own()) {
                const rr::Robot& r = pilot.world().robots()[i];
                taken |= static_cast<int>(r.x) / 200 == slot.x && static_cast<int>(r.y) / 200 == slot.y;
            }
            if (taken || next >= waiting.size()) continue;
            pilot.select({waiting[next++]});
            pilot.click_cell(slot);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                pilot.click_base(1);
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(20);
    }
}

// Mission 6: the enemies all stand around the own base, and the wave of the falling base destroys every one of them.
// One homing launcher on four legs, ordered in time, then takes the computer's base alone.
void outlive_the_base(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    player.press(kSpaceKey);
    player.click(94, 245);   // the homing missile
    player.click(490, 150);  // four legs
    player.press(kEnterKey);
    player.press(kSpaceKey);
    for (int round = 0; round < 9000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (pilot.world().base(0).standing || r.siege == 1) continue;
            pilot.select({i});
            if (!pilot.mission().selected().empty()) pilot.click_base(1);
        }
        player.frames(20);
    }
}

// ... and mission 5, saved: mission 6 is next.
bool save_after_the_fifth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots) {
    if (!save_after_the_fourth_mission(paks, renderer, watch, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 5)) return false;
    player.shot("m5-start");
    ride_the_wind(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, 5, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m5-won");
    save_won_mission(player, "ij");
    watch.claim(game.menu().level() == 6, "mission 6 is next");
    return game.menu().level() == 6;
}

// ... and mission 6, saved: mission 7 is next.
bool save_after_the_sixth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots) {
    if (!save_after_the_fifth_mission(paks, renderer, watch, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 6)) return false;
    player.shot("m6-start");
    outlive_the_base(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, 6, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m6-won");
    save_won_mission(player, "kl");
    watch.claim(game.menu().level() == 7, "mission 7 is next");
    return game.menu().level() == 7;
}

// ... and missions 7 and 8, saved: mission 9 is next.
bool save_after_the_eighth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots) {
    if (!save_after_the_sixth_mission(paks, renderer, watch, folder, shots)) return false;
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        // A stronger and wider wave of the own base: the pilot wins fifteen times in sixteen, without it one in four.
        if (!load_and_start(player, 7, {"Wucht", "Reichweite der"})) return false;
        player.shot("m7-start");
        storm(player);
        const rr::World& world = *game.mission()->world();
        tell(watch, 7, world);
        watch.claim(world.outcome() == rr::Outcome::kWon,
                    "won by fighting, lost robots: " + std::to_string(world.losses()));
        if (world.outcome() != rr::Outcome::kWon) return false;
        player.shot("m7-won");
        save_won_mission(player, "mn");
        watch.claim(game.menu().level() == 8, "mission 8 is next");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 8)) return false;
    player.shot("m8-start");
    // The squads come to the base: its rocket launchers meet them there.
    overrun(player, 700, 2000);
    const rr::World& world = *game.mission()->world();
    tell(watch, 8, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m8-won");
    save_won_mission(player, "op");
    watch.claim(game.menu().level() == 9, "mission 9 is next");
    return game.menu().level() == 9;
}

// ... and missions 9 and 10, saved: mission 11 is next. Before mission 9 the professor's money goes into the base:
// three more upgrades make it last longer and build faster, and one booster arms the first robot. A fourth upgrade
// would leave too little for the inventions before mission 15.
bool save_after_the_tenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots) {
    if (!save_after_the_eighth_mission(paks, renderer, watch, folder, shots)) return false;
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        if (!load_and_start(player, 9,
                            {"Produktionszeit", "Basisenergie", "Automatische Regeneration", "B:Feuerkraft"}))
            return false;
        player.shot("m9-start");
        hold_the_ring(player);
        const rr::World& world = *game.mission()->world();
        tell(watch, 9, world);
        watch.claim(world.outcome() == rr::Outcome::kWon,
                    "won by fighting, lost robots: " + std::to_string(world.losses()));
        if (world.outcome() != rr::Outcome::kWon) return false;
        player.shot("m9-won");
        save_won_mission(player, "qr");
        watch.claim(game.menu().level() == 10, "mission 10 is next");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots, watch};
    if (!load_and_start(player, 10)) return false;
    player.shot("m10-start");
    // Rocket launchers on amphibian legs go straight through the deep water to the base of the computer, eight at a
    // time: one by one the erasers on the way take them.
    overrun(player, 0, 0, 5, 8);
    const rr::World& world = *game.mission()->world();
    tell(watch, 10, world);
    watch.claim(world.outcome() == rr::Outcome::kWon,
                "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot("m10-won");
    save_won_mission(player, "st");
    watch.claim(game.menu().level() == 11, "mission 11 is next");
    return game.menu().level() == 11;
}

// ... and missions 11 and 12, saved: mission 13 is next. A try in which the last cube ends up beside a wall, where it
// cannot unfold, or the last jet cars stay out of reach of a beam, is loaded again, as a player would do, and started
// a little later.
bool save_after_the_twelfth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                    const std::string& folder, const std::string& shots) {
    if (!save_after_the_tenth_mission(paks, renderer, watch, folder, shots)) return false;
    for (const int level : {11, 12}) {
        bool won = false;
        for (int attempt = 0; attempt < 8 && !won; ++attempt) {
            const auto play = [&](Player& player) {
                if (!load_and_start(player, level)) return false;
                player.shot(level == 11 ? "m11-start" : "m12-start");
                for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
                player.frames(attempt * 7);
                if (level == 11)
                    shut_the_cubes(player);
                else
                    corner_the_jets(player);
                const rr::World& world = *player.game.mission()->world();
                tell(watch, level, world);
                return world.outcome() == rr::Outcome::kWon;
            };
            if (!worth_showing(paks, renderer, watch, folder, play)) continue;
            rr::Game game(paks, renderer, folder);
            Player player{game, renderer, shots, watch};
            if (!play(player)) continue;
            player.shot(level == 11 ? "m11-won" : "m12-won");
            save_won_mission(player, level == 11 ? "uv" : "wx");
            won = game.menu().level() == level + 1;
        }
        watch.claim(won, "won by fighting within eight tries, the next mission is up");
        if (!won) return false;
    }
    return true;
}

// ... and missions 13 and 14, saved: mission 15 is next. A lost try is loaded again, as a player would do, and started
// a little later.
bool save_after_the_fourteenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                       const std::string& folder, const std::string& shots) {
    if (!save_after_the_twelfth_mission(paks, renderer, watch, folder, shots)) return false;
    for (const int level : {13, 14}) {
        bool won = false;
        for (int attempt = 0; attempt < 8 && !won; ++attempt) {
            const auto play = [&](Player& player) {
                if (!load_and_start(player, level)) return false;
                player.shot(level == 13 ? "m13-start" : "m14-start");
                player.frames(attempt * 37);
                if (level == 13)
                    slip_past_the_cars(player);
                else
                    bomb_the_far_base(player);
                const rr::World& world = *player.game.mission()->world();
                tell(watch, level, world);
                return world.outcome() == rr::Outcome::kWon;
            };
            if (!worth_showing(paks, renderer, watch, folder, play)) continue;
            rr::Game game(paks, renderer, folder);
            Player player{game, renderer, shots, watch};
            if (!play(player)) continue;
            player.shot(level == 13 ? "m13-won" : "m14-won");
            save_won_mission(player, level == 13 ? "yz" : "ab");
            won = game.menu().level() == level + 1;
        }
        watch.claim(won, "won by fighting within eight tries, the next mission is up");
        if (!won) return false;
    }
    return true;
}

// ... and mission 15, saved: mission 16 is next. A lost try is loaded again, as a player would do, and started a little
// later.
bool save_after_the_fifteenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                      const std::string& folder, const std::string& shots) {
    if (!save_after_the_fourteenth_mission(paks, renderer, watch, folder, shots)) return false;
    bool won = false;
    for (int attempt = 0; attempt < 8 && !won; ++attempt) {
        const auto play = [&](Player& player) {
            if (!load_and_start(player, 15, {"I:weakest first", "I:shielded start", "I:self repair"})) return false;
            player.shot("m15-start");
            for (int i = 0; i < 1200 && player.game.mission()->flying(); ++i) player.frames(1);
            // The strike wins from about every second start time; a lost one is loaded again and started a little
            // later.
            player.frames(attempt * 49);
            strike_first(player);
            const rr::World& world = *player.game.mission()->world();
            tell(watch, 15, world);
            return world.outcome() == rr::Outcome::kWon;
        };
        if (!worth_showing(paks, renderer, watch, folder, play)) continue;
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots, watch};
        if (!play(player)) continue;
        player.shot("m15-won");
        save_won_mission(player, "cd");
        won = game.menu().level() == 16;
    }
    watch.claim(won, "won by fighting within eight tries, the next mission is up");
    return won;
}

// From the saved campaign after mission 15 to its end: the film before mission 16, the mission won by mouse and
// keyboard, the outro, the credits and the hideout that follows. No cheat and no state set.
void finish_the_campaign(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch, const std::string& folder,
                         const std::string& shots, const std::string& films) {
    const bool filmed = re::file_exists(re::native_path(films + "/outro.avi"));
    rr::Game game(paks, renderer, folder, films);
    Player player{game, renderer, shots, watch};
    for (int i = 0; i < 3 && game.films(); ++i) player.press(re::kVkEscape);  // logos and intro
    watch.claim(load_and_start(player, 16), "mission 16 is loaded and started");
    if (!game.mission()) return;
    if (filmed) {
        watch.claim(game.films() && game.films()->name() == "aliens", "the film before the last mission");
        player.frames(3 * rr::kFramesPerSecond);
        player.shot("m16-film-aliens");
        end_film(player, "aliens");
    }
    open_the_way(player);
    const rr::World& world = *game.mission()->world();
    tell(watch, 16, world);
    watch.claim(world.outcome() == rr::Outcome::kWon, "a robot reaches the super weapon");
    if (world.outcome() != rr::Outcome::kWon) return;
    player.shot("m16-won");
    watch.now("The end of the war\nOutro and credits");
    player.press(kEnterKey);
    player.frames(20);
    player.shot("m16-doors");
    for (int i = 0; i < 200 && !game.films() && !game.credits(); ++i) player.frames(1);
    if (filmed) {
        watch.claim(game.films() && game.films()->name() == "outro", "the outro behind the doors");
        player.frames(3 * rr::kFramesPerSecond);
        player.shot("m16-film-outro");
        end_film(player, "outro");
    }
    player.frames(1);
    watch.claim(game.credits() != nullptr, "then the credits");
    player.frames(10 * rr::kFramesPerSecond);
    player.shot("m16-credits");
    int frames = 0;
    while (game.credits() && ++frames < 600 * rr::kFramesPerSecond) player.frames(1);
    watch.claim(!game.credits(), "they come to their end");
    player.doors();
    watch.claim(!game.mission() && game.menu().level() == 17 && player.says("speichern"), "back in the hideout");
    player.click(200, 250);
    player.click(300, 168);  // no saving
    watch.claim(player.says("Verlorene Robos"), "the report of the advisor");
    player.click(116, 437);  // the representative
    watch.claim(player.says("Retter"), "her words on the end of the war");
    player.shot("m16-ending");
}

}  // namespace rr::pilot
