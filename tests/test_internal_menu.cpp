// The menu behind F10 and its teleporter: the game driven by events, and every map of the data loaded once.
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "gfx/image.h"
#include "player.h"
#include "re/menu_standard.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;
using rr::test::picture;
using rr::test::Player;
using rr::test::store_in;

RE_TEST_DATA(internal_menu_teleports) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::string saves = rr::test::temp_folder("rr-teleport");
    for (int slot = 1; slot <= 9; ++slot) rr::test::remove_file(saves + "/rr-save" + std::to_string(slot) + ".txt");
    const std::string shots = rr::test::exe_folder() + "/menu-shots";
    rr::test::make_folder(shots);

    std::map<std::string, std::string> ini = {{"skip_intro", "1"}};
    rr::Game game(paks, *renderer, saves);
    game.add_internal_menu(store_in(ini), true);
    Player player{game};

    const std::vector<re::menu::Entry> entries = game.internal_menu()->entries();
    std::string problems;
    for (const std::string& problem : re::menu::standard_problems(entries.data(), entries.size()))
        problems += " " + problem;
    check(problems.empty(), "the standard tabs:" + problems);

    // From the first screen of the program.
    player.press(re::kVkF10);
    if (!player.is("Game last_side ask")) return;
    player.press(re::kVkPrior);
    if (!player.is("Cheats level Red Star 1")) return;
    player.press(re::kVkRight, 2);
    player.press(re::kVkDown);
    player.is("Cheats kit as carried");
    rr::write_png(shots + "/teleporter-main-menu.png", picture(game, *renderer));
    player.press(re::kVkDown);
    player.down(re::kVkReturn);
    player.down(re::kVkReturn);  // held: it means nothing to the mission
    player.up(re::kVkReturn);
    check(game.take_jumped() == "a-03" && game.mission() && game.mission()->world(), "into Red Star 3");
    if (!game.mission() || !game.mission()->world()) return;
    check(game.menu().level() == 3 && game.menu().money() == rr::Menu::kStartMoney, "the campaign stands there");

    // In the mission: it stands still, and the key that leaves the menu means nothing else.
    player.frames(120);
    player.down(re::kVkF10);
    player.down(re::kVkF10);  // held
    player.up(re::kVkF10);
    check(game.internal_menu()->is_open(), "F10 opens it in the mission");
    const int frames = game.mission()->frames();
    player.frames(120);
    check(game.mission()->frames() == frames, "the game stands still");
    check(game.going_sounds().empty(), "and is silent");
    rr::write_png(shots + "/teleporter-mission.png", picture(game, *renderer));
    player.down(re::kVkEscape);
    player.down(re::kVkEscape);
    player.up(re::kVkEscape);
    check(!game.internal_menu()->is_open() && !game.mission()->building(), "closed, nothing else");
    player.frames(10);
    check(game.mission()->frames() == frames + 10, "it goes on");

    // Everything: Space activates and must not open the build screen.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkLeft);
    if (!player.is("Cheats level Red Star 2")) return;
    player.press(re::kVkDown);
    player.press(re::kVkRight, 2);
    if (!player.is("Cheats kit everything")) return;
    player.press(re::kVkDown);
    player.down(re::kVkSpace);
    player.down(re::kVkSpace);
    player.up(re::kVkSpace);
    check(game.take_jumped() == "a-02" && game.mission() && !game.mission()->building(), "into Red Star 2");
    const rr::Purchases bought = game.menu().purchases();
    check(
        game.menu().money() > 90000000 && bought.boosters == 0x1FF && bought.upgrades == 0xFF && bought.inventions == 7,
        "with everything");
    player.frames(60);

    // The other side, whose human is player 1.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkRight, 15);
    if (!player.is("Cheats level Terraflux 1")) return;
    player.press(re::kVkDown, 2);
    player.press(re::kVkReturn);
    check(game.take_jumped() == "b-01" && game.mission() && game.mission()->world(), "into Terraflux 1");
    if (!game.mission() || !game.mission()->world()) return;
    check(game.mission()->world()->human() == 1, "as player 1");
    check(game.menu().level() == 1 && game.menu().side() == 1, "the campaign of Terraflux stands there");
    player.frames(120);

    // A map that belongs to no mission shows its ground alone and leaves the campaign as it is.
    const std::vector<rr::Level> levels = rr::levels_of(paks);
    check(levels.size() > 32, "maps beside the missions");
    if (levels.size() <= 32) return;
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkRight, 16);
    if (!player.is("Cheats level " + levels[32].name)) return;
    player.press(re::kVkDown, 2);
    player.press(re::kVkReturn);
    check(game.take_jumped() == levels[32].map && game.mission() && !game.mission()->world(), "a map alone");
    check(game.menu().level() == 1 && game.menu().side() == 1, "the campaign stays");
    player.frames(120);

    // And back to the main menu.
    player.press(re::kVkF10);
    player.press(re::kVkDown);
    if (!player.is("Cheats home")) return;
    player.press(re::kVkReturn);
    check(game.take_jumped() == "menu" && !game.mission(), "the main menu");
    check(game.menu().screen() == rr::Menu::Screen::kTalk && game.menu().talk().choices.size() > 1, "with its answers");
    player.frames(2);
    rr::write_png(shots + "/after-home.png", picture(game, *renderer));

    // The mouse: the tab, a row forward and back.
    player.press(re::kVkF10);
    player.press(re::kVkNext);
    if (!player.is("Game last_side ask")) return;
    picture(game, *renderer);
    player.click(413, 84);                                      // the tab of the cheats
    if (!player.is("Cheats level " + levels[32].name)) return;  // the choice is kept
    player.click(320, 156);
    player.is("Cheats kit as carried");  // everything is the last: round to the first
    player.click(320, 156, rr::Event::Type::kRightClick);
    player.is("Cheats kit everything");
    player.press(re::kVkEscape);

    // A setting is written at once.
    player.press(re::kVkF10);
    player.press(re::kVkNext);
    player.press(re::kVkDown);
    player.press(re::kVkRight);
    check(ini["skip_intro"] == "0", "skip_intro is off");
    // The key of the menu can be another one.
    player.press(re::kVkNext, 3);
    player.is("Controls menu_key F10");
    player.press(re::kVkReturn);
    player.press('W');  // no F key: the row keeps waiting
    player.press(re::kVkF9);
    check(ini["menu_key"] == "F9", "F9 from now on: " + ini["menu_key"]);
    // The volumes and the sides.
    player.press(re::kVkPrior);
    player.is("Sound music_volume 30");
    player.press(re::kVkRight);
    player.press(re::kVkDown);
    player.press(re::kVkLeft);
    player.press(re::kVkDown);
    player.press(re::kVkRight);
    check(ini["music_volume"] == "35" && ini["sfx_volume"] == "90" && ini["reverse_stereo"] == "1",
          "music " + ini["music_volume"] + ", sounds " + ini["sfx_volume"] + ", swapped " + ini["reverse_stereo"]);
    rr::write_png(shots + "/settings.png", picture(game, *renderer));
    player.press(re::kVkF10);
    check(game.internal_menu()->is_open(), "F10 does nothing any more");
    player.press(re::kVkF9);
    check(!game.internal_menu()->is_open(), "F9 closes");

    for (int slot = 1; slot <= 9; ++slot)
        check(rr::test::read_file(saves + "/rr-save" + std::to_string(slot) + ".txt").empty(), "nothing saved");
}

// Without cheats the menu has the settings and the controls alone.
RE_TEST_DATA(internal_menu_hides_the_teleporter_without_cheats) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    std::map<std::string, std::string> ini = {{"menu_key", "F5"}};
    rr::Game game(paks, *renderer, {}, {}, 1);
    game.add_internal_menu(store_in(ini), false);
    Player player{game};
    player.frames(60);  // the doors
    player.press(re::kVkF10);
    check(!game.internal_menu()->is_open(), "the key is F5 here");
    player.press(re::kVkF5);
    player.press(re::kVkPrior);
    player.is("Controls menu_key F5");  // the last tab: no Cheats
    player.press(re::kVkNext);
    player.is("Game last_side ask");
}

// Every map of the data, as the teleporter reaches it, loads and shows something.
RE_TEST_DATA(internal_menu_every_level_loads) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const std::string shots = rr::test::exe_folder() + "/level-shots";
    rr::test::make_folder(shots);
    const std::vector<rr::Level> levels = rr::levels_of(paks);
    int missions = 0;
    for (const rr::Level& level : levels) missions += level.number != 0;
    check(missions == 32, "the 16 missions of either side, got " + std::to_string(missions));
    std::string failed;
    for (const rr::Level& level : levels) {
        try {
            const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
            const rr::Purchases all{(1u << rr::kBoosters) - 1, (1u << rr::kUpgrades) - 1, (1u << rr::kInventions) - 1};
            rr::Mission mission(paks, level.side, level.number, *renderer, all, nullptr,
                                level.number ? std::string() : level.map);
            for (int i = 0; i < 200; ++i) mission.frame({});  // the camera flies to the base
            rr::Image image;
            if (renderer->begin_frame(640, 480, 0)) {
                mission.draw();
                renderer->end_frame(&image);
            }
            rr::write_png(shots + "/" + level.map + ".png", image);
            size_t lit = 0;
            for (const uint32_t pixel : image.pixels) lit += (pixel & 0xFFFFFF) != 0;
            if (lit < image.pixels.size() / 20) failed += " " + level.map + " (black)";
        } catch (const std::exception& error) {
            failed += " " + level.map + " (" + error.what() + ")";
        }
    }
    check(failed.empty(), "levels that do not load:" + failed);
}
