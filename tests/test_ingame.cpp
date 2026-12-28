// The keys and the menus of a running mission, driven by the events of a player through the whole Game. The places of
// the clicks are those of the original's picture, as tools/oracle/scenarios/ingame.txt and options.txt use them.
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/picture.h"
#include "game/game.h"
#include "game/save.h"
#include "game/screenshot.h"
#include "gfx/png.h"
#include "options.h"
#include "platform/files.h"
#include "player.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;
using rr::test::Player;

namespace {

using Type = rr::Event::Type;

// A game in mission A1, reached as a player with cheats would.
struct InMission {
    const rr::PakSet paks;
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    std::map<std::string, std::string> ini = {{"skip_intro", "1"}};
    std::wstring saves, shots;
    std::unique_ptr<rr::Game> game;
    std::unique_ptr<Player> player;

    explicit InMission(const std::string& data) : paks(rr::find_pak_folder(rr::test::widen(data))) {
        saves = rr::test::temp_folder(L"rr-ingame");
        for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
            rr::test::remove_file(saves + L"/rr-save" + std::to_wstring(slot) + L".txt");
        shots = rr::test::exe_folder() + L"/ingame-shots";
        rr::test::make_folder(shots);
        game = std::make_unique<rr::Game>(paks, *renderer, saves);
        game->add_internal_menu(rr::test::store_in(ini), true);
        player = std::make_unique<Player>(Player{*game});
        player->press(re::kVkF10);
        player->press(re::kVkPrior);
        teleport(2);
    }
    // From the open F10 menu, `down` rows above "Go there".
    void teleport(int down) {
        player->press(re::kVkDown, down);
        player->press(re::kVkReturn);
    }
    void again() {
        player->press(re::kVkF10);
        teleport(0);
    }
    void shot(const char* name) {
        rr::write_png(shots + L"/" + rr::test::widen(name) + L".png", rr::test::picture(*game, *renderer));
    }
    int ticks() const { return game->mission()->world()->ticks(); }
    // The first answer on screen leads here.
    std::string first() const {
        const rr::Talk& talk = game->menu().talk();
        return talk.choices.empty() ? std::string() : talk.choices.front().target;
    }
    size_t answers() const { return game->menu().talk().choices.size(); }
    // An answer by the keys of the menu.
    void choose(const std::string& target) {
        const rr::Talk& talk = game->menu().talk();
        for (size_t i = 0; i < talk.choices.size(); ++i)
            if (talk.choices[i].target == target) {
                player->press(re::kVkDown, static_cast<int>(i) + 1);
                player->press(re::kVkReturn);
                return;
            }
        check(false, "no answer " + target);
    }
    // A button held over (x, y) for so many frames.
    void hold(int x, int y, int frames, Type button = Type::kClick) {
        game->input({button, x, y, 0});
        player->frames(frames);
        game->input({button == Type::kClick ? Type::kRelease : Type::kRightRelease, x, y, 0});
    }
};

}  // namespace

RE_TEST_DATA(ingame_esc_opens_the_room_and_the_mission_stands_still) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(400);

    player.press(re::kVkEscape);
    check(game.in_room(), "Esc opens the room");
    std::vector<std::string> targets;
    for (const rr::Choice& choice : game.menu().talk().choices) targets.push_back(choice.target);
    check(targets == std::vector<std::string>{"return_to_game", "restart_game", "ask_newgame", "multiplayer", "load",
                                              "options", "areyousure_quit"},
          "the answers of do_menu_in_game");
    const int ticks = at.ticks();
    const rr::Camera camera = game.mission()->camera();
    player.down(re::kVkRight);
    player.frames(120);
    player.up(re::kVkRight);
    check(at.ticks() == ticks && game.mission()->camera().x == camera.x, "nothing moves behind the room");
    at.shot("room");
    // The other characters take no click: the president's representative stands left.
    player.click(115, 440);
    check(at.first() == "return_to_game", "only the robot");

    player.press(re::kVkEscape);
    check(!game.in_room(), "Esc goes back");
    player.frames(60);
    check(at.ticks() > ticks, "the mission goes on");
    player.press(re::kVkEscape);
    player.click(300, 75);  // Zurück zur Mission
    check(!game.in_room(), "back by the answer");

    // On the build screen Esc closes that and opens no room.
    player.press(re::kVkSpace);
    player.press(re::kVkEscape);
    check(!game.in_room() && !game.mission()->building(), "Esc leaves the build screen");

    player.press(re::kVkEscape);
    const int before = at.ticks();
    player.click(300, 100);  // Mission neu starten
    check(!game.in_room() && game.mission() && at.ticks() < before, "the mission begins again");

    // A saved game of mission 2.
    check(rr::write_save(at.saves, 1, {"two", 0, 1000, {{"CURRENT_LEVEL", 2}}}), "saved game written");
    player.press(re::kVkEscape);
    at.choose("load");
    at.choose("load_slot_1");
    check(!game.mission() && game.menu().level() == 2, "the saved game is loaded, the mission is over");
    player.frames(200);  // the doors

    at.again();
    check(game.mission() != nullptr, "in a mission again");
    player.press(re::kVkEscape);
    check(game.in_room(), "and its room");
    player.click(300, 125);  // Neue Kampagne starten
    check(at.first() == "answer_newgame", "asked first: " + at.first());
    player.press(re::kVkReturn);
    at.choose("do_newgame");
    check(!game.mission() && game.menu().level() == 1, "a new campaign ends the mission");
    player.frames(200);

    at.again();
    player.press(re::kVkEscape);
    player.click(300, 225);  // Spiel verlassen
    player.press(re::kVkReturn);
    at.choose("quit_01");
    for (int i = 0; i < 3 && !game.quit(); ++i) player.press(re::kVkReturn);
    check(game.quit(), "quit from the room");
}

RE_TEST_DATA(ingame_options_change_sound_and_camera) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(400);
    const auto options = [&] { return game.menu().options(); };
    const auto open = [&](int page) {
        player.click(300, 200);  // Einstellungen vornehmen
        check(at.first() == "do_options", "the robot asks first");
        player.click(300, 300);
        check(at.first() == "options_sound", "the three pages");
        player.click(300, page);
    };
    check(options().camera.scroll == 55 && options().camera.rotate == 50 && options().camera.zoom == 50 &&
              options().sound.effects == 95 && options().sound.music == 30 && !options().sound.reverse_stereo,
          "the defaults of adjust.ini and of the original");

    player.press(re::kVkEscape);
    player.click(300, 200);
    player.click(300, 300);
    at.shot("options");
    player.click(300, 97);  // Sound
    check(at.answers() == 4 && game.menu().talk().choices[0].setting == "sound_fx_volume", "the sound page");
    at.shot("sound");
    at.hold(300, 308, 30, Type::kRightClick);
    check(options().sound.effects == 100, "the right button raises the effects, to 100 at most");
    at.hold(300, 333, 10);
    check(options().sound.music == 19, "the left one lowers the music a step a frame");
    player.frames(10);
    check(options().sound.music == 19, "and it stops when the button is let go");
    player.click(300, 358);  // Stereoeffekte umkehren
    check(options().sound.reverse_stereo && at.answers() == 4, "the switch flips and the page stays");
    check(game.menu().take_options_changed() && !game.menu().take_options_changed(), "the program hears of it once");
    at.shot("sound-changed");
    player.click(300, 383);  // Zurück
    check(at.first() == "return_to_game", "back to the menu of the mission");

    open(122);  // Display
    check(at.answers() == 7, "the display page");
    for (const int line : {283, 333}) player.click(300, line);
    check(at.answers() == 7 && !game.menu().take_options_changed(), "what reads inaktiv changes nothing");
    at.shot("video");
    const rr::PictureOptions untouched;
    check(options().picture == untouched && untouched.gamma_value() == 1, "it starts as the software original");
    for (const int line : {233, 258, 308}) player.click(300, line);
    check(options().picture.mipmaps && options().picture.filter && options().picture.shadows && at.answers() == 7 &&
              game.menu().take_options_changed(),
          "mip-maps, filter and shadows switch on");
    at.hold(300, 358, 15, Type::kRightClick);
    check(options().picture.gamma == 41, "the gamma goes up a step a frame");
    at.shot("video-changed");
    player.click(300, 383);
    check(at.first() == "return_to_game", "back");

    open(147);  // Steuerung
    check(at.answers() == 4 && game.menu().talk().choices[0].setting == "scroll_speed", "the controls page");
    at.hold(300, 308, 20);
    at.hold(300, 333, 5, Type::kRightClick);
    at.hold(300, 358, 80);
    check(options().camera.scroll == 34 && options().camera.rotate == 56 && options().camera.zoom == 0,
          "three sliders: " + std::to_string(options().camera.scroll) + " " + std::to_string(options().camera.rotate) +
              " " + std::to_string(options().camera.zoom));
    at.shot("controls");
    player.press(re::kVkEscape);

    const auto scrolled = [&](int key) {
        const float from = game.mission()->camera().x;
        player.down(key);
        player.frames(10);
        player.up(key);
        return std::fabs(game.mission()->camera().x - from);
    };
    const float slow = scrolled(re::kVkLeft);
    player.press(re::kVkEscape);
    open(147);
    at.hold(300, 308, 80, Type::kRightClick);
    player.press(re::kVkEscape);
    const float fast = scrolled(re::kVkRight);
    check(slow > 0 && fast > slow * 2,
          "the camera scrolls as the slider says: " + std::to_string(slow) + " " + std::to_string(fast));
}

RE_TEST_DATA(ingame_help_and_pause) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);
    rr::Mission& mission = *game.mission();
    at.shot("view");

    player.press(re::kVkF1);
    check(mission.helping(), "F1 shows the help");
    int ticks = at.ticks();
    player.frames(60);
    check(at.ticks() > ticks, "the game goes on behind it");
    at.shot("help");
    player.press(re::kVkF1);
    check(!mission.helping(), "F1 takes it away");

    player.press('P');
    check(mission.paused(), "P pauses");
    ticks = at.ticks();
    const int frames = mission.frames();
    const int seconds = mission.seconds();
    player.frames(120);
    check(at.ticks() == ticks && mission.frames() == frames && mission.seconds() == seconds, "nothing moves");
    at.shot("pause");
    // The camera and the commands still work.
    const float x = mission.camera().x;
    player.down(re::kVkRight);
    player.frames(10);
    player.up(re::kVkRight);
    check(std::fabs(mission.camera().x - x) > 1,
          "the camera scrolls while paused: " + std::to_string(mission.camera().x));
    player.press('P');
    player.frames(60);
    check(!mission.paused() && at.ticks() > ticks, "P goes on");

    // F, M and S: the software renderer of the original has nothing they switch.
    const rr::Image before = rr::test::picture(game, *at.renderer);
    for (const int key : {0x46, 0x4D, 0x53}) player.press(key);  // F, M, S
    check(rr::test::picture(game, *at.renderer).pixels == before.pixels && !mission.paused() && !mission.helping(),
          "F, M and S change nothing");

    player.press('D');
    check(mission.take_screenshot_request() && !mission.take_screenshot_request(), "D asks for one picture");
    const std::string name = rr::save_screenshot(at.saves, before);
    const std::wstring path = at.saves + L"/" + rr::test::widen(name);
    check(!name.empty() && rr::decode_tga(rr::test::read_file(path)).pixels == before.pixels,
          "written as TGA: " + name);
    const std::string next = rr::save_screenshot(at.saves, before);
    check(!next.empty() && next != name, "no picture is overwritten: " + next);
    rr::test::remove_file(path);
    rr::test::remove_file(at.saves + L"/" + rr::test::widen(next));
}

RE_TEST_DATA(ingame_camera_keys) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);
    rr::Mission& mission = *game.mission();
    const auto go = [&](int key) {
        player.press(key);
        player.frames(60);
        return mission.camera();
    };
    const auto same = [](const rr::Camera& a, const rr::Camera& b) {
        return a.heading == b.heading && a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const rr::Camera home = mission.camera();

    const rr::Camera turned = go(re::kVkF4);
    check(std::fabs(std::fabs(turned.heading - home.heading) - 128) < 1 && turned.x == home.x, "F4 turns half round");

    // Without a key kept, F5 does nothing; Shift keeps the camera, the key alone flies back.
    check(same(go(re::kVkF5), turned), "nothing kept yet");
    player.down(re::kVkShift);
    player.press(re::kVkF5);
    player.up(re::kVkShift);
    check(!mission.messages().empty() && mission.messages().back().find('1') != std::string::npos,
          "it says which position was kept");
    go(re::kVkF4);
    check(same(go(re::kVkF5), turned), "F5 goes back to it");
    for (const int key : {re::kVkF6, re::kVkF7, re::kVkF8}) {
        player.down(re::kVkShift);
        player.press(key);
        player.up(re::kVkShift);
        const rr::Camera kept = mission.camera();
        go(re::kVkF4);
        check(same(go(key), kept), "F" + std::to_string(key - re::kVkF1 + 1) + " keeps one of its own");
    }

    // Ctrl+F1 to F4, in mission 7 with its three bases (a-07.lgd); the fourth player has none there.
    player.press(re::kVkF10);
    player.press(re::kVkUp, 2);
    player.press(re::kVkRight, 6);
    player.press(re::kVkDown, 2);
    player.press(re::kVkReturn);
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A7");
    player.frames(600);
    constexpr float kBases[][2] = {{1900, 1500}, {8300, 8100}, {8500, 1500}};
    for (const int i : {1, 2, 0, 3}) {
        const rr::Camera from = game.mission()->camera();
        player.down(re::kVkControl);
        player.press(re::kVkF1 + i);
        player.up(re::kVkControl);
        player.frames(60);
        const rr::Camera to = game.mission()->camera();
        const std::string what = "Ctrl+F" + std::to_string(i + 1) + " at " + std::to_string(static_cast<int>(to.x)) +
                                 " " + std::to_string(static_cast<int>(to.y));
        if (i == 3)
            check(same(from, to), "no base, no flight: " + what);
        else
            check(std::fabs(to.x - kBases[i][0]) < 1 && std::fabs(to.y - kBases[i][1]) < 1 &&
                      to.heading == from.heading && to.z == from.z,
                  what);
    }
    check(!game.mission()->helping(), "Ctrl+F1 shows no help");
}

// The modern controls (modern_controls of roborumble.ini), from the file to the robots: the start of mission 1 with
// nothing but their inputs.
RE_TEST_DATA(ingame_modern_controls_play_the_start_of_mission_1) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    rr::Mission* mission = game.mission();
    if (!mission || !mission->world()) return check(false, "in mission A1");
    rr::World& world = *mission->world();
    const std::wstring file = rr::test::temp_folder(L"ini-modern") + L"/roborumble.ini";
    rr::set_ini_value(file, "modern_controls", "1");
    rr::set_ini_value(file, "key_screenshot", "F11");
    rr::set_ini_value(file, "key_up", "nonsense");
    game.menu().set_options(rr::option_values(file, game.menu().options()));
    const rr::ModernControls modern = game.menu().options().modern;
    check(modern.on && modern.screenshot == 0x7A && modern.up == 'W' && modern.attack_move == 'Q',
          "read from the file, a wrong name keeps the default");
    player.frames(600);  // the flight to the base

    const auto camera = [&] { return mission->camera(); };
    const auto held = [&](int key) {
        player.down(key);
        player.frames(20);
        player.up(key);
    };
    const auto mouse = [&](Type type, int x, int y, int turn = 0) { game.input({type, x, y, turn}); };
    const auto right = [&](int x, int y) { player.click(x, y, Type::kRightClick); };

    // The view: keys, wheel and middle button.
    const rr::Camera start = camera();
    held('D');
    const rr::Camera moved = camera();
    check(moved.x != start.x || moved.y != start.y, "D moves the view");
    check(!mission->take_screenshot_request(), "and takes no picture");
    held('A');
    check(std::abs(camera().x - start.x) < 1 && std::abs(camera().y - start.y) < 1, "A back");
    held('W'), held('S');
    player.press(0x7A);
    check(mission->take_screenshot_request(), "the key bound takes it");
    mouse(Type::kWheel, 0, 0, -120);
    check(camera().z < start.z, "the wheel towards the hand zooms out");
    mouse(Type::kWheel, 0, 0, 120);
    check(camera().z == start.z, "and back in");
    mouse(Type::kMove, 320, 200);
    mouse(Type::kMiddleClick, 320, 200);
    mouse(Type::kMove, 360, 160);  // the mission starts with the lowest pitch: up
    check(camera().heading != start.heading && camera().pitch != start.pitch, "the middle button turns and tilts");
    mouse(Type::kMove, 320, 200);
    mouse(Type::kMiddleRelease, 320, 200);
    check(camera().heading == start.heading && camera().pitch == start.pitch, "and back");
    mouse(Type::kMove, 360, 240);
    check(camera().heading == start.heading, "not once it is let go");

    // Where a left click on the map display leads, tried out: the pixel that brings the view nearest to a place.
    const auto pixel_of = [&](float x, float y) {
        int best_x = -1, best_y = -1;
        float best = 1e12f;
        for (int py = 0; py < 200; py += 2)
            for (int px = 440; px < 640; px += 2) {
                const rr::Camera before = camera();
                player.click(px, py);
                const float far = std::hypot(camera().x - x, camera().y - y);
                if ((camera().x != before.x || camera().y != before.y) && far < best)
                    best = far, best_x = px, best_y = py;
            }
        check(best < 600, "the left button on the map display moves the view there");
        return std::pair{best_x, best_y};
    };
    const auto centre = [&](size_t robot) -> std::optional<std::pair<int, int>> {
        const std::optional<rr::Box> box = mission->box_of(world.robots()[robot]);
        if (!box) return std::nullopt;
        return std::pair{(box->x1 + box->x2) / 2, (box->y1 + box->y2) / 2};
    };

    // Build: the first head and the first legs the mission offers, as on the original's screen.
    constexpr std::pair<int, int> kHeads[] = {{72, 64},  {83, 153},  {94, 245},  {104, 334},
                                              {153, 63}, {163, 153}, {171, 246}, {184, 329}};
    constexpr std::pair<int, int> kLegs[] = {{502, 62}, {491, 151}, {481, 247}, {472, 329},
                                             {581, 64}, {568, 151}, {561, 246}, {547, 331}};
    const size_t before = world.robots().size();
    player.press(re::kVkSpace);
    check(mission->building(), "Space opens the build screen");
    for (int i = 0; i < 8; ++i)
        if (world.offers_weapon(i)) {
            player.click(kHeads[i].first, kHeads[i].second);
            break;
        }
    for (int i = 0; i < 8; ++i)
        if (world.offers_legs(i)) {
            player.click(kLegs[i].first, kLegs[i].second);
            break;
        }
    player.click(323, 119);  // the robot in the middle
    right(323, 119);         // the right button closes the screen
    check(!mission->building() && !world.orders(0).empty(), "ordered");
    for (int i = 0; i < 6000 && world.robots().size() == before; ++i) game.frame();
    if (world.robots().size() == before) return check(false, "the robot is built");
    const size_t mine = world.robots().size() - 1;
    player.frames(120);

    // Select, keep the group, deselect, bring it back.
    const auto home_pixel = pixel_of(world.robots()[mine].x, world.robots()[mine].y);
    player.click(home_pixel.first, home_pixel.second);
    const auto own = centre(mine);
    if (!own) return check(false, "the robot is in the picture");
    player.click(own->first, own->second);
    check(mission->selected() == std::set<size_t>{mine}, "the left button selects");
    player.down(re::kVkControl);
    player.press('1');
    player.up(re::kVkControl);
    right(own->first, own->second);
    check(mission->selected().count(mine), "the right button deselects no more");
    player.click(320, 400);
    check(mission->selected().empty(), "the left one does, on empty ground");
    player.press('1');
    check(mission->selected() == std::set<size_t>{mine}, "Ctrl+1 keeps a group, 1 brings it");
    player.frames(60);

    // Order: the right button sends, the left one does not.
    const rr::Tile home = world.robots()[mine].target;
    right(320, 400);
    const rr::Tile sent = world.robots()[mine].target;
    check(sent != home, "the right button sends");
    player.click(200, 400);
    check(world.robots()[mine].target == sent, "the left one does not");
    player.press('1');

    // Attack: march towards the nearest enemy with the attack-move.
    const auto nearest_enemy = [&] {
        size_t found = 0;
        float best = 1e12f;
        const rr::Robot& from = world.robots()[mine];
        for (size_t i = 0; i < world.robots().size(); ++i) {
            const rr::Robot& other = world.robots()[i];
            const float far = std::hypot(other.x - from.x, other.y - from.y);
            if (other.player != 0 && !other.dead && far < best) best = far, found = i;
        }
        check(best < 1e12f, "there is an enemy");
        return found;
    };
    const size_t enemy = nearest_enemy();
    // The pixel first: trying them out deselects.
    const auto enemy_pixel = pixel_of(world.robots()[enemy].x, world.robots()[enemy].y);
    player.press('1');
    player.frames(60);
    player.click(enemy_pixel.first, enemy_pixel.second);
    const auto theirs = centre(enemy);
    if (!theirs) return check(false, "the enemy is in the picture");
    player.press('Q');
    player.click(theirs->first, theirs->second);
    check(world.robots()[mine].order == static_cast<int>(enemy), "the key and a click on an enemy attack it");
    const int hp = world.robots()[enemy].hp;
    for (int i = 0; i < 6000 && world.robots()[enemy].hp == hp && !world.robots()[mine].dead; ++i) game.frame();
    check(world.shots_fired(0) > 0 && world.robots()[enemy].hp < hp, "and it is hit");
    at.shot("modern-attack");
}

// The attack-move: it fights what comes into reach and walks on to where it was sent.
RE_TEST_DATA(ingame_modern_attack_move_fights_on_its_way) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    rr::Mission* mission = game.mission();
    if (!mission || !mission->world()) return check(false, "in mission A1");
    rr::World& world = *mission->world();
    rr::OptionValues options = game.menu().options();
    options.modern.on = true;
    game.menu().set_options(options);
    player.frames(600);

    const rr::Camera camera = mission->camera();
    const rr::Tile goal{static_cast<int>(camera.x / 200) + 2, static_cast<int>(camera.y / 200)};
    const auto found = rr::test::gather(world, 0, 1, goal, 1);
    if (found.empty()) return check(false, "a robot of ours");
    const size_t mine = found.front();
    player.frames(10);
    const std::optional<rr::Box> box = mission->box_of(world.robots()[mine]);
    if (!box) return check(false, "in the picture");
    player.click((box->x1 + box->x2) / 2, (box->y1 + box->y2) / 2);
    player.press('Q');
    player.click(320, 240);  // the ground in the middle of the picture
    const rr::Tile to = world.robots()[mine].target;
    // An enemy beside it: it takes it on by itself.
    const rr::Tile here{static_cast<int>(world.robots()[mine].x / 200), static_cast<int>(world.robots()[mine].y / 200)};
    const auto enemies = rr::test::gather(world, 1, 0, here, 1);
    if (enemies.empty()) return check(false, "an enemy");
    const size_t enemy = enemies.front();
    for (int i = 0; i < 1200 && world.robots()[mine].order < 0; ++i) game.frame();
    check(world.robots()[mine].order == static_cast<int>(enemy), "it attacks the enemy it sees");
    for (int i = 0; i < 6000 && !world.robots()[enemy].dead; ++i) game.frame();
    check(world.robots()[enemy].dead && !world.robots()[mine].dead, "and destroys it");
    player.frames(4);
    check(world.robots()[mine].target == to, "then it goes on to where it was sent");
}

// The keys of the modern set in the F10 menu, and their list behind F1.
RE_TEST_DATA(ingame_modern_keys_in_the_menu_and_the_help) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);
    player.press(re::kVkF10);
    player.press(re::kVkPrior);  // it opens on the teleporter, left of it
    player.is("Controls modern_controls off");
    player.press(re::kVkReturn);
    check(at.ini["modern_controls"] == "1", "switched on in the file");
    player.press(re::kVkDown);
    player.press(re::kVkReturn);
    player.press(re::kVkEscape);  // gives up, the menu stays
    check(game.internal_menu()->is_open() && at.ini.count("key_up") == 0, "Esc leaves the key as it is");
    player.press(re::kVkReturn);
    player.press(re::kVkSpace);  // cannot be bound
    player.press('I');
    check(at.ini["key_up"] == "I", "the next key is taken: " + at.ini["key_up"]);
    player.is("Controls key_up I");
    at.shot("modern-menu");
    player.press(re::kVkEscape);

    rr::OptionValues options = game.menu().options();
    options.modern.on = true;
    game.menu().set_options(options);
    player.press(re::kVkF1);
    player.frames(2);
    at.shot("modern-help");
}

RE_TEST_DATA(ingame_keys_and_gamma_change_the_picture) {
    InMission at(game_dir);
    rr::Game& game = *at.game;
    Player& player = *at.player;
    if (!game.mission() || !game.mission()->world()) return check(false, "in mission A1");
    player.frames(600);  // the flight to the base
    const rr::Camera camera = game.mission()->camera();
    rr::test::gather(*game.mission()->world(), 0, 1,
                     {static_cast<int>(camera.x / 200) + 1, static_cast<int>(camera.y / 200) + 1}, 3);
    player.frames(200);  // they have come out of their glow
    const auto look = [&] { return rr::test::picture(game, *at.renderer).pixels; };
    const std::vector<uint32_t> before = look();
    at.shot("picture-plain");
    const rr::PictureOptions& options = game.menu().options().picture;
    const std::pair<int, const bool*> keys[] = {
        {'F', &options.filter}, {'M', &options.mipmaps}, {'S', &options.shadows}};
    for (const auto& [key, on] : keys) {
        const std::string name(1, static_cast<char>(key));
        game.menu().take_options_changed();
        player.press(key);
        check(*on && game.menu().take_options_changed(), name + " switches on, and the program hears of it");
        check(look() != before, name + " changes the picture");
        at.shot(("picture-" + name).c_str());
        player.press(key);
        check(!*on && look() == before, name + " again gives the first picture back");
    }

    for (const auto& [key, on] : keys) player.press(key);
    player.frames(1);
    at.shot("picture-all");
    for (const auto& [key, on] : keys) player.press(key);

    rr::OptionValues brighter = game.menu().options();
    brighter.picture.gamma = 60;
    game.menu().set_options(brighter);
    const std::vector<uint32_t> bright = look();
    at.shot("picture-gamma");
    // Single pixels may get darker, as the glows are ORed into the picture.
    const auto sum = [](const std::vector<uint32_t>& pixels) {
        uint64_t green = 0;
        for (const uint32_t pixel : pixels) green += pixel >> 8 & 255;
        return green;
    };
    check(sum(bright) > sum(before) * 5 / 4, "more gamma makes the picture brighter");
}
