// The end of a mission and the saved games, driven by the events a player makes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "assets/map.h"
#include "assets/pak.h"
#include "game/game.h"
#include "game/preview.h"
#include "game/save.h"
#include "game/storm_drain.h"
#include "gfx/image.h"
#include "gfx/renderer.h"
#include "pilot/pilot.h"
#include "pilot/strategies.h"
#include "platform/window.h"
#include "re/file.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

using namespace rr::pilot;

// What the pilot claims is checked, what it reports is printed.
const Watch kTest{[](bool ok, const std::string& what) { check(ok, what); },
                  [](const std::string& line) { std::printf("%s\n", line.c_str()); }};

// A folder for saved games without any: the temp folder keeps what the last run left.
std::string no_saves(const char* name) {
    const std::string folder = rr::test::temp_folder(name);
    for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
        rr::test::remove_file(folder + "/rr-save" + std::to_string(slot) + ".txt");
    return folder;
}

}  // namespace

RE_TEST(campaign_values_and_saved_games) {
    const std::string table = "# side level: time efficiency energy\nside a 1: 195 100 3\nside b 1: 10 20 1\n";
    const std::vector<uint8_t> data(table.begin(), table.end());
    const rr::Records record = rr::parse_records(data, 0, 1);
    check(record.seconds == 195 && record.efficiency == 100 && record.energy == 3, "the records of a mission");
    check(rr::parse_records(data, 1, 1).efficiency == 20, "of the other side");
    check(rr::money_text(0) == "$0" && rr::money_text(1000) == "$1 000" && rr::money_text(6500000) == "$6 500 000",
          "money in groups of three");

    rr::Report report;
    report.seconds = 3725;
    report.most = {200, 59};
    check(rr::fill_report("Spieldauer: \\playing_time", report, "\n") == "Spieldauer: \\1:02:05", "a value column");
    check(rr::fill_report("lebte |OWN_MOST_RESISTANT Minuten", report, "\n") == "lebte 3 Minuten", "minutes");

    const std::string folder = no_saves("rr-saves");
    check(!rr::read_save(folder, 1), "no game yet");
    check(rr::write_save(folder, 1, {"-ab", 1, 6500000, {{"CURRENT_LEVEL", 2}, {"SEEN", 1}}}), "written");
    const auto save = rr::read_save(folder, 1);
    check(save && save->name == "-ab" && save->side == 1 && save->money == 6500000 &&
              save->variables.at("CURRENT_LEVEL") == 2 && save->variables.at("SEEN") == 1,
          "and read back");
    const std::string cut = "re-roborumble save 1\nname=x\nCURRENT_LEVEL=2\n";
    rr::test::write_file(folder + "/rr-save2.txt", {cut.begin(), cut.end()});
    check(!rr::read_save(folder, 2), "a file that stops early is no game");
    check(!rr::write_save("", 1, {}), "without a folder nothing is saved");
}

// Victory, the doors, the question, saving, the report of the advisor, and loading the game again.
RE_TEST_DATA(campaign_wins_reports_saves_and_loads) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-campaign");
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots, kTest};
    player.to_the_first_mission();
    check(game.mission() && game.mission()->world(), "the first mission runs");
    if (!game.mission() || !game.mission()->world()) return;
    player.frames(14 * rr::kFramesPerSecond);
    player.press(kReturn);
    check(!game.doors(), "Enter does nothing while it runs");

    player.cheat('W', 'N');
    check(game.mission()->world()->outcome() == rr::Outcome::kWon, "Shift+W+N wins");
    player.frames(5 * rr::kFramesPerSecond);
    player.shot("won");
    check(!game.doors() && game.mission(), "the message stays until Enter");
    player.press(kReturn);
    check(game.doors(), "the doors shut");
    player.frames(14);
    player.shot("doors");
    check(player.doors() == 30 - 1 - 14 + 15, "in 30 frames and open again in 15");
    check(!game.mission(), "back in the room");
    check(game.menu().level() == 2 && game.menu().money() == 6500000,
          "the next level; time and energy bonus on the account");
    check(player.says("speichern"), "the robot asks whether to save");
    player.shot("prompt");

    player.click(200, 250);
    player.click(300, 142);  // yes
    player.click(200, 250);  // "where?"
    check(game.menu().talk().choices.size() == 9, "nine slots");
    player.shot("slots");
    player.click(300, 155);  // the third
    check(game.menu().typing(), "and a name is asked for");
    player.press(kReturn);
    check(game.menu().typing(), "without one nothing is saved");
    for (const char c : std::string("abc")) player.send(rr::Event::Type::kChar, 0, 0, c);
    player.press(0x08);
    check(player.says("ab_"), "backspace takes a letter away");
    player.shot("name");
    player.press(kReturn);

    check(player.says("Spieldauer: \\0:00:14") && player.says("\\0:03:15"), "the report: time and record");
    check(player.says("Effizienz: \\0 %") && player.says("\\$3 000 000"), "efficiency and time bonus");
    player.shot("report");
    player.click(200, 250);
    check(player.says("Info des Tages"), "one fact of the day");
    player.shot("fact");
    player.click(200, 250);
    player.shot("tip");
    check(game.menu().talk().shown, "a tip for the next mission");
    player.click(200, 250);
    check(!game.menu().talk().shown, "and the bubble closes");

    const auto saved = rr::read_save(folder, 3);
    check(saved && saved->name == "ab" && saved->money == 6500000 && saved->side == 0, "slot 3 holds the campaign");

    // A second start of the game: main menu, "load".
    rr::Game again(paks, *renderer, folder);
    Player loader{again, *renderer, shots, kTest};
    for (int i = 0; i < 8; ++i) loader.click(320, 440);
    loader.click(530, 130);
    loader.click(360, 435);  // the robot
    loader.click(200, 250);
    check(loader.says("Spiel laden"), "the main menu");
    loader.click(300, 120);
    check(again.menu().talk().choices.size() == 1 && loader.says("ab"), "the one saved game is listed");
    loader.shot("load");
    loader.click(300, 165);
    check(again.doors(), "doors to the loaded game");
    loader.doors();
    check(again.menu().level() == 2 && again.menu().money() == 6500000 && !again.mission(), "as it was saved");
    loader.shot("loaded");
    check(again.menu().talk().choices.size() == 2 && loader.says("Mission"), "the briefing is offered");
}

// Defeat: no report and no saving, the mission starts over.
RE_TEST_DATA(campaign_defeat_restarts_the_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, no_saves("rr-defeat"));
    Player player{game, *renderer, shots, kTest};
    player.to_the_first_mission();
    if (!game.mission() || !game.mission()->world()) return check(false, "the first mission runs");
    player.frames(2 * rr::kFramesPerSecond);
    player.press(0x20);  // the build screen
    check(game.mission()->building(), "open");
    player.cheat('L', 'S');
    player.frames(1);
    check(game.mission()->world()->outcome() == rr::Outcome::kLost && !game.mission()->building(),
          "Shift+L+S loses and closes the build screen");
    player.shot("lost");
    player.press(kReturn);
    player.doors();
    const rr::World* world = game.mission() ? game.mission()->world() : nullptr;
    check(
        world && world->outcome() == rr::Outcome::kRunning && world->funds(0) == 1600 && game.menu().money() == 2500000,
        "the mission starts over, the account is as before");
    player.shot("restarted");

    // The second try is won; "no" to saving goes straight to the report.
    player.cheat('W', 'N');
    player.press(kReturn);
    player.doors();
    player.click(200, 250);
    player.click(300, 168);  // no
    check(player.says("Verlorene Robos: \\0") && game.menu().level() == 2, "the report, without saving");
}

// From the start of the program to the debriefing of the first mission, won by fighting: no cheat, no state set.
RE_TEST_DATA(autopilot_wins_the_first_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, no_saves("rr-autopilot"));
    Player player{game, *renderer, shots, kTest};
    check(win_first_mission(player), "won by fighting");
    if (!game.mission() || game.mission()->world()->outcome() != rr::Outcome::kWon) return;
    player.shot("autopilot-won");
    player.press(kEnterKey);
    player.doors();
    player.click(200, 250);
    player.click(300, 168);  // no saving
    check(player.says("Verlorene Robos") && game.menu().level() == 2, "the debriefing of the advisor");
    player.shot("autopilot-report");
}

// From the start of the program to the running first mission of Terraflux, where one robot is built.
RE_TEST_DATA(autopilot_reaches_terraflux_1) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    rr::Game game(paks, *renderer, no_saves("rr-terraflux-1"));
    Player player{game, *renderer, shots, kTest};
    if (!start_terraflux(player)) return check(false, "mission 1 runs");
    const rr::World& world = *game.mission()->world();
    check(game.menu().side() == kTerraflux && world.human() == 1, "Terraflux, the human is player 1");
    const std::vector<rr::StartRobot> start = rr::load_map(paks, "b-01").robots;
    bool same = world.robots().size() == start.size();
    for (size_t i = 0; same && i < start.size(); ++i)
        same = rr::test::tile_of(world.robots()[i]) == rr::Tile{start[i][0], start[i][1]} &&
               world.robots()[i].player == start[i][2];
    check(same, "the map is b-01: its robots stand where its .ir says");

    for (int i = 0; i < 1200 && game.mission()->flying(); ++i) player.frames(1);
    player.press(kSpaceKey);
    check(game.mission()->building(), "the build screen opens");
    player.press(kEnterKey);
    player.press(kSpaceKey);
    const auto& orders = world.orders(world.human());
    check(orders.size() == 1 && orders[0].weapon == 8 && orders[0].legs == 8, "one robot of the parts 8 ordered");
    const auto built = [&] {
        size_t count = 0;
        for (const rr::Robot& r : world.robots())
            count += r.player == world.human() && r.weapon == 8 && r.legs == 8 && !r.dead;
        return count;
    };
    const size_t before = built();
    for (int i = 0; i < 3000 && built() == before; ++i) player.frames(1);
    check(built() == before + 1, "and it appears");
    player.frames(2 * rr::kFramesPerSecond);
    player.shot("terraflux-1");
}

// The save between the missions holds the side: the loaded campaign goes on with Terraflux, although the program that
// loads it has no side yet. The mission is won by the cheat of the original, the autopilot has no strategy for it.
RE_TEST_DATA(autopilot_wins_terraflux_1) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_1({paks, *renderer, kTest, no_saves("rr-autopilot-t1"), shots}), "mission 2 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_2) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_2({paks, *renderer, kTest, no_saves("rr-autopilot-t2"), shots}), "mission 3 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_3) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_3({paks, *renderer, kTest, no_saves("rr-autopilot-t3"), shots}), "mission 4 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_4) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_4({paks, *renderer, kTest, no_saves("rr-autopilot-t4"), shots}), "mission 5 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_5) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_5({paks, *renderer, kTest, no_saves("rr-autopilot-t5"), shots}), "mission 6 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_6) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_6({paks, *renderer, kTest, no_saves("rr-autopilot-t6"), shots}), "mission 7 is next");
}

RE_TEST_DATA(autopilot_wins_terraflux_7) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_terraflux_7({paks, *renderer, kTest, no_saves("rr-autopilot-t7"), shots}), "mission 8 is next");
}

RE_TEST_DATA(autopilot_wins_storm_drain) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-storm-drain");
    rr::Game game(paks, *renderer, folder);
    game.start_storm_drain();
    rr::Mission& mission = *game.mission();
    const rr::World& world = *mission.world();
    check(world.storm_drain() && mission.rain(), "the standalone mission starts in the rain");
    check((world.grid().at({15, 14}) & rr::kWater) != 0 && (world.grid().at({20, 14}) & rr::kPit) == 0,
          "the flooded basin has a dry cross passage");

    Player player{game, *renderer, {}, kTest};
    overrun(player, 1600, 0, 0, 3);
    std::printf("Storm Drain: %d ticks, %d robots lost, %d enemy shots\n", world.ticks(), world.losses(),
                world.shots_fired(0));
    check(world.shots_fired(0) > 0, "the defenders engage");
    check(world.outcome() == rr::Outcome::kWon, "the pumping station and its guards fall");
    if (world.outcome() != rr::Outcome::kWon) return;
    player.press(kReturn);
    check(!game.mission() && game.menu().level() == 1 && !rr::read_save(folder, 1),
          "returns to the menu without advancing a campaign or saving");
    const auto wet = [](rr::Mission& view) {
        check(view.rain() && !view.rain()->drops().empty(), "rain fills the view");
    };
    rr::test::compare_views(
        paks, rr::kStormDrainSide, rr::kStormDrainLevel,
        {{"storm-drain-intake", 260, {}, wet}, {"storm-drain-tunnels", 800, rr::test::Click{589, 70}, wet}});
}

RE_TEST_DATA(autopilot_saves_and_loads_terraflux) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-terraflux-save");
    {
        rr::Game game(paks, *renderer, folder);
        Player player{game, *renderer, {}, kTest};
        if (!start_terraflux(player)) return check(false, "mission 1 runs");
        player.frames(2 * rr::kFramesPerSecond);
        player.cheat('W', 'N');
        save_won_mission(player, "tf");
    }
    const auto saved = rr::read_save(folder, 3);
    check(saved && saved->side == kTerraflux, "slot 3 holds Terraflux");

    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, {}, kTest};
    check(load_and_start(player, 2, {}, kTerraflux), "mission 2 runs");
    check(game.menu().side() == kTerraflux && game.mission() && game.mission()->world()->human() == 1,
          "still on Terraflux");
}

RE_TEST_DATA(autopilot_wins_the_second_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_second_mission(paks, *renderer, kTest, no_saves("rr-autopilot-2"), shots),
          "mission 3 is next");
}

RE_TEST_DATA(autopilot_wins_the_third_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_third_mission(paks, *renderer, kTest, no_saves("rr-autopilot-3"), shots), "mission 4 is next");
}

RE_TEST_DATA(autopilot_wins_the_fourth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_fourth_mission(paks, *renderer, kTest, no_saves("rr-autopilot-4"), shots),
          "mission 5 is next");
}

RE_TEST_DATA(autopilot_wins_the_sixth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_sixth_mission(paks, *renderer, kTest, no_saves("rr-autopilot-6"), shots), "mission 7 is next");
}

RE_TEST_DATA(autopilot_wins_the_seventh_and_eighth_missions) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_eighth_mission(paks, *renderer, kTest, no_saves("rr-autopilot-7"), shots),
          "mission 9 is next");
}

RE_TEST_DATA(autopilot_wins_the_ninth_to_sixteenth_missions_and_ends_the_campaign) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/autopilot-shots";
    rr::test::make_folder(shots);
    const std::string folder = no_saves("rr-autopilot-9");
    const bool saved = save_after_the_fifteenth_mission(paks, *renderer, kTest, folder, shots);
    check(saved, "mission 16 is next");
    const std::string films = rr::find_pak_folder(rr::test::path_of_argument(game_dir)) + "/../PAK2";
    if (saved) finish_the_campaign(paks, *renderer, kTest, folder, shots, films);
}

RE_TEST_DATA(campaign_losing_the_last_mission_plays_its_film) {
    const std::string data = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    const rr::PakSet paks(data);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    const std::string folder = no_saves("rr-lost-16");
    check(rr::write_save(folder, 3, {"ef", 0, 100, {{"CURRENT_LEVEL", 16}}}), "written");
    const std::string films = data + "/../PAK2";
    if (!re::file_exists(re::native_path(films + "/outro2.avi"))) return;
    rr::Game game(paks, *renderer, folder, films);
    Player player{game, *renderer, shots, kTest};
    for (int i = 0; i < 3 && game.films(); ++i) player.press(re::kVkEscape);
    check(load_and_start(player, 16) && game.films(), "started, behind the film of the aliens");
    if (!game.mission()) return;
    player.press(re::kVkEscape);
    player.cheat('L', 'S');
    player.press(kEnterKey);
    for (int i = 0; i < 200 && !game.films(); ++i) player.frames(1);
    check(game.films() && game.films()->name() == "outro2", "the film of the lost war");
    player.frames(3 * rr::kFramesPerSecond);
    player.shot("m16-film-outro2");
    player.press(re::kVkEscape);
    player.doors();
    check(!game.films() && game.mission() && game.mission()->world()->outcome() == rr::Outcome::kRunning,
          "the mission starts again");
}

RE_TEST_DATA(autopilot_wins_the_fifth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string shots = rr::test::exe_folder() + "/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_fifth_mission(paks, *renderer, kTest, no_saves("rr-autopilot-5"), shots), "mission 6 is next");
}

// A booster is bought by input through the professor's talk, saved, loaded and built into a robot.
RE_TEST_DATA(campaign_booster_is_bought_saved_loaded_and_built) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-booster");
    const std::string shots = rr::test::exe_folder() + "/shop-shots";
    rr::test::make_folder(shots);
    constexpr unsigned kBought = 1u << rr::kPowerBooster;
    {
        rr::Game game(paks, *renderer, folder);
        Player player{game, *renderer, shots, kTest};
        const auto choices = [&]() -> const std::vector<rr::Choice>& { return game.menu().talk().choices; };
        for (int i = 0; i < 8; ++i) player.click(320, 440);
        player.click(530, 130);
        player.click(297, 437);  // the professor
        for (int i = 0; i < 5; ++i) player.click(200, 100);
        check(player.says("Booster"), "what he sells");
        player.click(320, 125);
        player.click(200, 100);
        check(choices().size() == 10 && !choices()[2].disabled, "nine boosters and the way back");
        check(choices()[6].disabled && choices()[7].disabled && player.says("???"), "three are not known yet");
        player.shot("list");
        player.click(320, 222);  // "???"
        check(choices().size() == 10, "takes no click");
        player.click(320, 122);
        check(player.says("$1 000 000"), "he names his price");
        player.shot("price");
        player.click(200, 100);
        player.click(320, 120);  // agreed
        check(game.menu().money() == 1500000 && game.menu().boosters() == kBought, "paid and owned");
        player.shot("bought");
        player.click(200, 100);  // "it is yours"
        player.click(320, 125);
        player.click(200, 100);
        check(choices().size() == 10 && choices()[2].disabled, "not sold twice");
        player.shot("list-owned");
        player.click(320, 296);  // "let it be"
        player.click(320, 190);  // and go
        check(!game.menu().talk().shown, "the professor is done");

        player.click(237, 437);  // the spy
        player.click(200, 100);
        player.click(320, 144);  // information
        check(player.says("000 ist cool"), "he names his price");
        player.shot("spy-price");
        player.click(200, 100);
        const int before = game.menu().money();
        player.click(320, 120);  // agreed
        const int paid = before - game.menu().money();
        check(paid >= 400000 && paid <= 600000 && paid % 50000 == 0, "paid " + std::to_string(paid));
        check(player.says("ersten Mission"), "what he knows of mission 1");
        player.click(200, 100);
        check(!game.menu().talk().shown, "and that was it");
        player.click(237, 437);
        check(!game.menu().talk().shown, "once a mission");

        player.click(116, 437);  // the representative
        player.brief_and_start();
        if (!game.mission() || !game.mission()->world()) return check(false, "the first mission runs");
        player.cheat('W', 'N');
        player.frames(5 * rr::kFramesPerSecond);
        save_won_mission(player, "gh");
    }
    const auto saved = rr::read_save(folder, 3);
    check(saved && saved->variables.at("BOOSTERS") == static_cast<int>(kBought), "the booster is in the saved game");

    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots, kTest};
    if (!load_and_start(player, 2)) return check(false, "mission 2 runs");
    check(game.menu().boosters() == kBought, "still owned");
    const rr::World& world = *game.mission()->world();
    player.press(0x20);  // the build screen
    player.frames(20);
    check(game.mission()->chosen_booster() == -1, "no booster to begin with");
    player.send(rr::Event::Type::kMove, 203, 427, 0);
    player.frames(20);
    const std::vector<std::string> hover = game.mission()->description();
    check(!hover.empty() && hover.front() == "Feuerkraftbooster" && hover.back() == "Preis 50.", "its name and price");
    player.shot("build-hover");
    player.click(203, 427);
    check(game.mission()->chosen_booster() == rr::kPowerBooster, "chosen");
    player.shot("build-chosen");
    const int funds = world.funds(0),
              cost = world.cost(game.mission()->chosen().first, game.mission()->chosen().second, rr::kPowerBooster);
    player.click(320, 130);
    check(world.funds(0) == funds - cost && !world.orders(0).empty() &&
              world.orders(0).back().booster == rr::kPowerBooster,
          "ordered with it");
    const size_t robots = world.robots().size();
    const auto boosted = [&] {
        for (size_t i = robots; i < world.robots().size(); ++i)
            if (world.robots()[i].player == 0 && world.robots()[i].booster == rr::kPowerBooster) return true;
        return false;
    };
    for (int i = 0; i < 3000 && !boosted(); ++i) player.frames(1);
    check(boosted(), "built with it");
}

// The camouflage, from the professor before mission 15 to a robot that is not seen: all by input.
RE_TEST_DATA(campaign_camouflage_is_bought_built_and_hides_the_robot) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-camouflage");
    const std::string shots = rr::test::exe_folder() + "/shop-shots";
    rr::test::make_folder(shots);
    // The maximum defense booster and its three parts: the camouflage is sold to who has exactly one maximum.
    constexpr int kDefense = 1 << 0 | 1 << 1 | 1 << 5 | 1 << 8, kMoney = 20000000;
    check(rr::write_save(folder, 3, {"camo", 0, kMoney, {{"CURRENT_LEVEL", 15}, {"BOOSTERS", kDefense}}}), "written");
    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots, kTest};
    for (int i = 0; i < 8; ++i) player.click(320, 440);
    player.click(530, 130);
    player.click(360, 435);
    player.click(200, 250);
    player.click(300, 120);  // load
    player.click(300, 165);
    player.doors();
    check(game.menu().level() == 15, "loaded");

    player.click(297, 437);  // the professor
    for (int i = 0; i < 5; ++i) player.click(200, 100);
    check(choose(player, "Booster"), "asked for a booster");
    check(choose(player, "Tarnung"), "the camouflage is on his list");
    check(choose(player, "Einverstanden"), "agreed");
    check(game.menu().money() == kMoney - 15000000, "paid " + std::to_string(kMoney - game.menu().money()));
    check(game.menu().boosters() == (kDefense | 1u << rr::kCloakBooster), "owned");
    for (int i = 0; i < 16 && game.menu().talk().choices.size() < 2; ++i)
        player.click(200, game.menu().banner().empty() ? 100 : 250);

    player.click(116, 437);  // the representative
    player.click(300, 142);  // the briefing
    for (int i = 0; i < 6 && game.menu().talk().choices.size() < 2; ++i) player.click(200, 250);
    player.click(300, 165);  // start
    player.click(200, 250);
    player.doors();
    if (!game.mission() || !game.mission()->world()) return check(false, "mission 15 runs");
    const rr::World& world = *game.mission()->world();
    for (int i = 0; i < 1200 && game.mission()->flying(); ++i) player.frames(1);
    player.press(kSpaceKey);  // the build screen
    player.frames(20);
    player.click(524, 436);  // the camouflage
    check(game.mission()->chosen_booster() == rr::kCloakBooster, "chosen");
    player.shot("camouflage-chosen");
    player.click(320, 130);
    check(!world.orders(0).empty() && world.orders(0).back().booster == rr::kCloakBooster, "ordered with it");
    player.press(kSpaceKey);
    const auto hidden = [&] {
        for (const rr::Robot& r : world.robots())
            if (!r.dead && r.player == 0 && r.booster == rr::kCloakBooster) return r.cloaked;
        return false;
    };
    for (int i = 0; i < 3000 && !hidden(); ++i) player.frames(1);
    check(hidden(), "built, and nobody sees it");
}

// The start of the original as the videos and rr_soft.exe show it (docs/exploration.md): logos, on the first start the
// intro, the president and the choice of the side; later the doors open on the main menu. The pictures go to
// start-shots.
RE_TEST_DATA(startup_runs_as_the_original) {
    const std::string data = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    const rr::PakSet paks(data);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string folder = no_saves("rr-start");
    const std::string shots = rr::test::exe_folder() + "/start-shots";
    rr::test::make_folder(shots);
    const std::string films = data + "/../PAK2";
    const bool filmed = re::file_exists(re::native_path(films + "/topware.avi"));

    rr::Game first(paks, *renderer, folder, films);
    Player player{first, *renderer, shots, kTest};
    check(first.menu().last_side() == 0 && !first.doors(), "the first start has no side and no doors");
    if (filmed) {
        // topware 3 s, logo 3 s, then the title film of 15 s.
        const std::array<std::pair<const char*, const char*>, 3> logos = {
            {{"1-topware", "topware"}, {"2-metropolis", "logo"}, {"3-title", "rr-logo"}}};
        for (const auto& [name, film] : logos) {
            while (first.films() && first.films()->name() != film) player.frames(1);
            player.frames(name[0] == '3' ? 11 * rr::kFramesPerSecond : 2 * rr::kFramesPerSecond);
            player.shot(name);
        }
        player.press(re::kVkEscape);
        check(first.films() && first.films()->name() == "intro0", "then the intro");
        player.press(re::kVkEscape);
        check(!first.films(), "over");
    }
    player.shot("4-president");
    for (int i = 0; i < 8; ++i) player.click(320, 440);
    check(first.menu().screen() == rr::Menu::Screen::kChoose && first.menu().last_side() == 0, "the choice");
    player.shot("5-choose");
    player.click(530, 370);  // Terraflux
    check(first.menu().last_side() == 2, "chosen and to be remembered");
    player.shot("6-representative");

    for (int side = 1; side <= 2; ++side) {
        rr::Game later(paks, *renderer, folder, {}, side);
        Player back{later, *renderer, shots, kTest};
        check(later.doors() && later.menu().screen() == rr::Menu::Screen::kTalk && later.menu().side() == side - 1 &&
                  later.menu().talk().choices.size() == 5,
              "a later start: the main menu of the side behind the doors");
        back.shot("7-doors-shut");
        back.frames(8);
        back.shot("8-doors-opening");
        back.doors();
        back.shot(side == 1 ? "9-main-menu-red-star" : "9-main-menu-terraflux");
    }

    // "New campaign", "yes": the doors shut, darken, and the intro and the president follow.
    rr::Game again(paks, *renderer, folder, films, 1);
    Player restart{again, *renderer, shots, kTest};
    if (filmed) {
        check(again.films() && again.films()->name() == "topware", "a later start shows the logos");
        restart.press(re::kVkEscape);
    }
    check(!again.films(), "and no intro");
    restart.doors();
    restart.click(300, 70);
    check(restart.says("neues Spiel"), "new campaign asks");
    restart.click(200, 250);
    restart.click(300, 145);
    check(again.doors() && again.menu().last_side() == 0, "the doors shut, the side is forgotten");
    restart.frames(70);
    restart.shot("10-doors-darkening");
    check(again.doors() && !again.films(), "still dark doors");
    restart.doors();
    if (filmed) {
        check(again.films() && again.films()->name() == "intro0", "the intro, without the logos");
        restart.frames(5 * rr::kFramesPerSecond);
        restart.shot("11-intro");
        restart.press(re::kVkEscape);
        check(!again.films(), "over");
    }
    check(again.menu().screen() == rr::Menu::Screen::kIntro, "the president");
}
