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

#include "assets/pak.h"
#include "game/game.h"
#include "game/preview.h"
#include "game/save.h"
#include "gfx/png.h"
#include "gfx/renderer.h"
#include "platform/files.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/vk.h"
#include "support.h"

using re::test::check;

namespace {

constexpr int kShiftKey = 0x10, kReturn = 0x0D;

// A folder for saved games without any: the temp folder keeps what the last run left.
std::wstring no_saves(const wchar_t* name) {
    const std::wstring folder = rr::test::temp_folder(name);
    for (int slot = 1; slot <= rr::kSaveSlots; ++slot)
        rr::test::remove_file(folder + L"/rr-save" + std::to_wstring(slot) + L".txt");
    return folder;
}

struct Player {
    rr::Game& game;
    rr::Renderer& renderer;
    std::wstring shots;

    void send(rr::Event::Type type, int x, int y, int key) { game.input({type, x, y, key}); }
    void frames(int count) {
        for (int i = 0; i < count; ++i) game.frame();
    }
    // A click and a frame; the pointer then rests out of the way of the answers.
    void click(int x, int y) {
        send(rr::Event::Type::kClick, x, y, 0);
        send(rr::Event::Type::kRelease, x, y, 0);
        send(rr::Event::Type::kMove, 600, 300, 0);
        frames(1);
    }
    void press(int key) {
        send(rr::Event::Type::kKey, 0, 0, key);
        send(rr::Event::Type::kKeyUp, 0, 0, key);
        frames(1);
    }
    void cheat(int first, int second) {
        for (const int key : {kShiftKey, first, second}) send(rr::Event::Type::kKey, 0, 0, key);
        for (const int key : {kShiftKey, first, second}) send(rr::Event::Type::kKeyUp, 0, 0, key);
        frames(1);
    }
    // Through the doors: how many frames they took.
    int doors() {
        int count = 0;
        while (game.doors() && count < 200) frames(1), ++count;
        return count;
    }
    void shot(const wchar_t* name) {
        rr::Image picture;
        renderer.begin_frame(640, 480, 0);
        game.draw();
        renderer.end_frame(&picture);
        check(rr::write_png(shots + L"/" + name + L".png", picture), "picture written");
    }
    std::string said() const {
        std::string out;
        for (const std::string& line : game.menu().talk().caption) out += line + "\n";
        for (const rr::Choice& choice : game.menu().talk().choices)
            for (const std::string& line : choice.lines) out += line + "\n";
        return out;
    }
    bool says(const char* text) const { return said().find(text) != std::string::npos; }

    // As tools/oracle/scenarios/briefing.txt does it: the talk of the president, Red Star, the briefing, start.
    void to_the_first_mission() {
        for (int i = 0; i < 8; ++i) click(320, 440);
        click(530, 130);
        brief_and_start();
    }
    void brief_and_start() {
        for (int i = 0; i < 3; ++i) click(200, 250);
        click(300, 169);
        click(200, 300);
        click(380, 141);
        for (int i = 0; i < 4; ++i) click(200, 250);
        click(300, 169);
        click(200, 250);
    }
};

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

    const std::wstring folder = no_saves(L"rr-saves");
    check(!rr::read_save(folder, 1), "no game yet");
    check(rr::write_save(folder, 1, {"-ab", 1, 6500000, {{"CURRENT_LEVEL", 2}, {"SEEN", 1}}}), "written");
    const auto save = rr::read_save(folder, 1);
    check(save && save->name == "-ab" && save->side == 1 && save->money == 6500000 &&
              save->variables.at("CURRENT_LEVEL") == 2 && save->variables.at("SEEN") == 1,
          "and read back");
    const std::string cut = "re-roborumble save 1\nname=x\nCURRENT_LEVEL=2\n";
    rr::test::write_file(folder + L"/rr-save2.txt", {cut.begin(), cut.end()});
    check(!rr::read_save(folder, 2), "a file that stops early is no game");
    check(!rr::write_save(L"", 1, {}), "without a folder nothing is saved");
}

// Victory, the doors, the question, saving, the report of the advisor, and loading the game again.
RE_TEST_DATA(campaign_wins_reports_saves_and_loads) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring folder = no_saves(L"rr-campaign");
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots};
    player.to_the_first_mission();
    check(game.mission() && game.mission()->world(), "the first mission runs");
    if (!game.mission() || !game.mission()->world()) return;
    player.frames(14 * rr::kFramesPerSecond);
    player.press(kReturn);
    check(!game.doors(), "Enter does nothing while it runs");

    player.cheat('W', 'N');
    check(game.mission()->world()->outcome() == rr::Outcome::kWon, "Shift+W+N wins");
    player.frames(5 * rr::kFramesPerSecond);
    player.shot(L"won");
    check(!game.doors() && game.mission(), "the message stays until Enter");
    player.press(kReturn);
    check(game.doors(), "the doors shut");
    player.frames(14);
    player.shot(L"doors");
    check(player.doors() == 30 - 1 - 14 + 15, "in 30 frames and open again in 15");
    check(!game.mission(), "back in the room");
    check(game.menu().level() == 2 && game.menu().money() == 6500000,
          "the next level; time and energy bonus on the account");
    check(player.says("speichern"), "the robot asks whether to save");
    player.shot(L"prompt");

    player.click(200, 250);
    player.click(300, 142);  // yes
    player.click(200, 250);  // "where?"
    check(game.menu().talk().choices.size() == 9, "nine slots");
    player.shot(L"slots");
    player.click(300, 155);  // the third
    check(game.menu().typing(), "and a name is asked for");
    player.press(kReturn);
    check(game.menu().typing(), "without one nothing is saved");
    for (const char c : std::string("abc")) player.send(rr::Event::Type::kChar, 0, 0, c);
    player.press(0x08);
    check(player.says("ab_"), "backspace takes a letter away");
    player.shot(L"name");
    player.press(kReturn);

    check(player.says("Spieldauer: \\0:00:14") && player.says("\\0:03:15"), "the report: time and record");
    check(player.says("Effizienz: \\0 %") && player.says("\\$3 000 000"), "efficiency and time bonus");
    player.shot(L"report");
    player.click(200, 250);
    check(player.says("Info des Tages"), "one fact of the day");
    player.shot(L"fact");
    player.click(200, 250);
    player.shot(L"tip");
    check(game.menu().talk().shown, "a tip for the next mission");
    player.click(200, 250);
    check(!game.menu().talk().shown, "and the bubble closes");

    const auto saved = rr::read_save(folder, 3);
    check(saved && saved->name == "ab" && saved->money == 6500000 && saved->side == 0, "slot 3 holds the campaign");

    // A second start of the game: main menu, "load".
    rr::Game again(paks, *renderer, folder);
    Player loader{again, *renderer, shots};
    for (int i = 0; i < 8; ++i) loader.click(320, 440);
    loader.click(530, 130);
    loader.click(360, 435);  // the robot
    loader.click(200, 250);
    check(loader.says("Spiel laden"), "the main menu");
    loader.click(300, 120);
    check(again.menu().talk().choices.size() == 1 && loader.says("ab"), "the one saved game is listed");
    loader.shot(L"load");
    loader.click(300, 165);
    check(again.doors(), "doors to the loaded game");
    loader.doors();
    check(again.menu().level() == 2 && again.menu().money() == 6500000 && !again.mission(), "as it was saved");
    loader.shot(L"loaded");
    check(again.menu().talk().choices.size() == 2 && loader.says("Mission"), "the briefing is offered");
}

// Defeat: no report and no saving, the mission starts over.
RE_TEST_DATA(campaign_defeat_restarts_the_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, no_saves(L"rr-defeat"));
    Player player{game, *renderer, shots};
    player.to_the_first_mission();
    if (!game.mission() || !game.mission()->world()) return check(false, "the first mission runs");
    player.frames(2 * rr::kFramesPerSecond);
    player.press(0x20);  // the build screen
    check(game.mission()->building(), "open");
    player.cheat('L', 'S');
    player.frames(1);
    check(game.mission()->world()->outcome() == rr::Outcome::kLost && !game.mission()->building(),
          "Shift+L+S loses and closes the build screen");
    player.shot(L"lost");
    player.press(kReturn);
    player.doors();
    const rr::World* world = game.mission() ? game.mission()->world() : nullptr;
    check(
        world && world->outcome() == rr::Outcome::kRunning && world->funds(0) == 1600 && game.menu().money() == 2500000,
        "the mission starts over, the account is as before");
    player.shot(L"restarted");

    // The second try is won; "no" to saving goes straight to the report.
    player.cheat('W', 'N');
    player.press(kReturn);
    player.doors();
    player.click(200, 250);
    player.click(300, 168);  // no
    check(player.says("Verlorene Robos: \\0") && game.menu().level() == 2, "the report, without saving");
}

namespace {

constexpr int kSpaceKey = 0x20, kEnterKey = 0x0D;
constexpr int kLeftKey = 0x25, kUpKey = 0x26, kRightKey = 0x27, kDownKey = 0x28;

// Plays a mission as a player does: it reads the positions of the robots and acts with mouse and keyboard only.
struct Autopilot {
    Player& player;
    bool by_map = false;        // the camera jumps over the map display before it scrolls
    bool stop_at_edge = false;  // where the camera cannot come closer, give up at once, not after 400 frames

    // Without the shake of a blown base (a_blown_base_draws_its_rings has it): the strategies here are tuned to the
    // frame, and a turned camera changes when and where their clicks land.
    rr::Mission& mission() {
        player.game.mission()->hold_still();
        return *player.game.mission();
    }
    const rr::World& world() { return *mission().world(); }

    std::array<float, 3> on_screen(const rr::Robot& r) {
        return rr::project(mission().camera(), rr::game_view(0, 0, 1), r.x, r.y, 0);
    }
    // Holds the arrow keys until the robot is well inside the picture, or the camera stops at the edge of the map.
    void scroll_to(const rr::Robot& r) { scroll_to(r.x, r.y); }
    void scroll_to(float world_x, float world_y) {
        const std::array<float, 3> now = rr::project(mission().camera(), rr::game_view(0, 0, 1), world_x, world_y, 0);
        if (by_map && (now[2] <= 0 || now[0] < 160 || now[0] > 480 || now[1] < 120 || now[1] > 360)) {
            const auto [x, y] = on_map(world_x, world_y);
            player.send(rr::Event::Type::kRightClick, x, y, 0);
            player.frames(1);
        }
        for (int i = 0; i < 400; ++i) {
            const std::array<float, 3> at =
                rr::project(mission().camera(), rr::game_view(0, 0, 1), world_x, world_y, 0);
            std::vector<int> keys;
            // What lies behind the eye (no depth) is further down; where it shows says nothing.
            if (at[2] <= 0)
                keys.push_back(kDownKey);
            else if (at[0] < 160)
                keys.push_back(kLeftKey);
            if (at[2] > 0 && at[0] > 480) keys.push_back(kRightKey);
            if (at[2] > 0 && at[1] < 120) keys.push_back(kUpKey);
            if (at[2] > 0 && at[1] > 360) keys.push_back(kDownKey);
            if (keys.empty()) return;
            const float x = mission().camera().x, y = mission().camera().y;
            for (const int key : keys) player.send(rr::Event::Type::kKey, 0, 0, key);
            player.frames(1);
            for (const int key : keys) player.send(rr::Event::Type::kKeyUp, 0, 0, key);
            if (stop_at_edge && mission().camera().x == x && mission().camera().y == y) return;
        }
    }
    // The pixel of the map display at the top right that stands for a point of the world, with the camera of the
    // missions, which looks up the map (engine/game/minimap.cpp).
    std::pair<int, int> on_map(float world_x, float world_y) {
        const auto half = [](int cells) {
            const int halved = cells / 2;  // whole cells, as the original counts
            return static_cast<int>(std::lround(halved * 200 / 128.0f));
        };
        const rr::Grid& grid = world().grid();
        return {613 - half(grid.width) + static_cast<int>((grid.width * 100.0f - world_x) / 150),
                40 + half(grid.height) + static_cast<int>((grid.height * 100.0f - world_y) / 150)};
    }
    // A point of the robot's box that no robot built after it covers: the click takes the newest one there.
    std::optional<std::pair<int, int>> point_on(size_t robot) {
        const std::vector<rr::Robot>& robots = world().robots();
        const std::optional<rr::Box> box = mission().box_of(robots[robot]);
        if (!box) return std::nullopt;
        for (int y = box->y1 + 4; y < box->y2 - 3; y += 6)
            for (int x = box->x1 + 4; x < box->x2 - 3; x += 6) {
                if (x < 8 || y < 8 || x > 631 || y > 471) continue;
                bool covered = false;
                for (size_t i = robot + 1; i < robots.size() && !covered; ++i) {
                    const std::optional<rr::Box> other = robots[i].dead ? std::nullopt : mission().box_of(robots[i]);
                    covered = other && other->x1 < x && x < other->x2 && other->y1 < y && y < other->y2;
                }
                if (!covered) return std::pair{x, y};
            }
        return std::nullopt;
    }
    // A click on the base of the computer, or beside it, where no robot is in the way.
    void click_base(int owner = 1) {
        const rr::Tile base = world().base(owner).at;
        scroll_to(base.x * 200.0f + 100, base.y * 200.0f + 100);
        for (const rr::Tile d : {rr::Tile{0, 0}, rr::Tile{0, 1}, rr::Tile{-1, 0}, rr::Tile{1, 0}, rr::Tile{0, -1}}) {
            const std::array<float, 3> at =
                rr::project(mission().camera(), rr::game_view(0, 0, 1), (base.x + d.x) * 200.0f + 100,
                            (base.y + d.y) * 200.0f + 100, 0);
            const int x = static_cast<int>(at[0]), y = static_cast<int>(at[1]);
            bool covered = x < 8 || y < 8 || x > 631 || y > 471;
            for (const rr::Robot& r : world().robots()) {
                const std::optional<rr::Box> box = r.dead ? std::nullopt : mission().box_of(r);
                covered |= box && box->x1 < x && x < box->x2 && box->y1 < y && y < box->y2;
            }
            if (!covered) return player.click(x, y);
        }
    }
    // A click on the ground of a cell, at a point of it where no robot is in the way: the selection walks there.
    bool click_cell(rr::Tile cell) {
        scroll_to(cell.x * 200.0f + 100, cell.y * 200.0f + 100);
        for (const auto [dx, dy] : {std::pair{100, 100}, {50, 50}, {150, 50}, {50, 150}, {150, 150}}) {
            const std::array<float, 3> at =
                rr::project(mission().camera(), rr::game_view(0, 0, 1), cell.x * 200.0f + dx, cell.y * 200.0f + dy, 0);
            const int x = static_cast<int>(at[0]), y = static_cast<int>(at[1]);
            bool covered = at[2] <= 0 || x < 8 || y < 8 || x > 631 || y > 471;
            for (const rr::Robot& r : world().robots()) {
                const std::optional<rr::Box> box = r.dead ? std::nullopt : mission().box_of(r);
                covered |= box && box->x1 < x && x < box->x2 && box->y1 < y && y < box->y2;
            }
            if (!covered) {
                player.click(x, y);
                return true;
            }
        }
        return false;
    }
    // These own robots into the selection and no other: a right click, then Ctrl and a click on each.
    void select(const std::vector<size_t>& robots) {
        player.send(rr::Event::Type::kRightClick, 600, 300, 0);
        player.send(rr::Event::Type::kKey, 0, 0, 0x11);
        for (const size_t i : robots) {
            if (world().robots()[i].dead) continue;
            scroll_to(world().robots()[i]);
            if (mission().selected().count(i)) continue;
            if (const auto at = point_on(i)) player.click(at->first, at->second);
        }
        player.send(rr::Event::Type::kKeyUp, 0, 0, 0x11);
    }
    // The living own robots, by group 1.
    std::vector<size_t> own() {
        std::vector<size_t> out;
        for (size_t i = 0; i < world().robots().size(); ++i)
            if (!world().robots()[i].dead && world().robots()[i].player == 0) out.push_back(i);
        return out;
    }
    // Every own robot into the selection: Ctrl and a click on each one not yet in it.
    void gather() {
        player.send(rr::Event::Type::kRightClick, 600, 300, 0);
        player.send(rr::Event::Type::kKey, 0, 0, 0x11);
        for (const size_t i : own()) {
            scroll_to(world().robots()[i]);
            if (mission().selected().count(i)) continue;
            if (const auto at = point_on(i)) player.click(at->first, at->second);
        }
        player.send(rr::Event::Type::kKeyUp, 0, 0, 0x11);
    }
    // The enemy closest to the own robots, -1 with none left.
    int next_enemy() {
        float x = 0, y = 0;
        const std::vector<size_t> mine = own();
        if (mine.empty()) return -1;
        for (const size_t i : mine) x += world().robots()[i].x, y += world().robots()[i].y;
        x /= mine.size(), y /= mine.size();
        int best = -1;
        float nearest = 0;
        for (size_t i = 0; i < world().robots().size(); ++i) {
            const rr::Robot& r = world().robots()[i];
            if (r.dead || r.player == 0) continue;
            const float d = (r.x - x) * (r.x - x) + (r.y - y) * (r.y - y);
            if (best < 0 || d < nearest) best = static_cast<int>(i), nearest = d;
        }
        return best;
    }
};

// The first mission, won by fighting: as many chain guns as the funds pay for, all of them after the nearest enemy.
bool win_first_mission(Player& player) {
    player.to_the_first_mission();
    if (!player.game.mission() || !player.game.mission()->world()) return false;
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    player.press(kSpaceKey);
    while (pilot.world().funds(0) >= pilot.world().rules().cost(0, 0)) player.press(kEnterKey);
    player.press(kSpaceKey);
    for (int i = 0; i < 20000 && !pilot.world().orders(0).empty(); ++i) player.frames(1);
    check(pilot.world().orders(0).empty(), "the army is built");

    int target = -1;
    for (int round = 0; round < 600 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        if (round % 2 == 0 || target < 0 || pilot.world().robots()[target].dead) {
            pilot.gather();
            target = pilot.next_enemy();
            if (target < 0) break;
            pilot.scroll_to(pilot.world().robots()[target]);
            if (const auto at = pilot.point_on(target)) player.click(at->first, at->second);
        }
        player.frames(rr::kFramesPerSecond);
    }
    return pilot.world().outcome() == rr::Outcome::kWon;
}

// The later missions: robots of one head on two legs whenever the funds reach. Each shoots at the nearest enemy close
// within reach, else it goes for the base of the computer; without that base it hunts what is left. With a guard it
// only takes on what comes that close to its own base.
void overrun(Player& player, float reach, float guard = 0, int legs = 0, int wave = 1) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRocketLauncher = 1, kAmphibian = 5;
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(kRocketLauncher, legs);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);  // the rocket launcher
            if (legs == kAmphibian) player.click(568, 150);
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        // Who needs which order: by the enemy to attack, -1 for the base.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const bool base = pilot.world().base(1).standing;
            int enemy = -1;
            float best = base ? reach * reach : 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0) continue;
                const float home_x = other.x - pilot.world().base(0).at.x * 200.0f,
                            home_y = other.y - pilot.world().base(0).at.y * 200.0f;
                if (guard > 0 && home_x * home_x + home_y * home_y > guard * guard) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 ? r.order != enemy : base && r.siege != 1) wanted[enemy].push_back(i);
        }
        // The base is attacked in waves: robots that have no order yet wait at home until there are enough.
        if (auto it = wanted.find(-1); it != wanted.end() && static_cast<int>(it->second.size()) < wave)
            wanted.erase(it);
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                if (pilot.world().base(1).standing) pilot.click_base();
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(20);
    }
}

// The base of mission 4 is walled in. Its south gate is open while a robot stands on the switch beside it: one goes
// there, the others walk out, and the last one follows before the doors have shut again. Returns who is still inside.
std::vector<size_t> leave_the_base(Autopilot& pilot) {
    constexpr rr::Tile kSwitch{7, 25}, kDoor{7, 26}, kRally{15, 30};
    std::vector<size_t> inside, others;
    int keeper = -1;
    for (const size_t i : pilot.own()) {
        const rr::Robot& r = pilot.world().robots()[i];
        const int x = static_cast<int>(r.x) / 200, y = static_cast<int>(r.y) / 200;
        if (x > 10 || y < 20 || y >= kDoor.y) continue;
        inside.push_back(i);
        if (x == kSwitch.x && y == kSwitch.y && r.next < 0)
            keeper = static_cast<int>(i);
        else
            others.push_back(i);
    }
    if (inside.empty()) return inside;
    if (keeper < 0) {
        pilot.select({inside.front()});
        pilot.click_cell(kSwitch);
        return inside;
    }
    for (const rr::Gate& gate : pilot.world().gates()) {
        if (gate.door.x != kDoor.x || gate.door.y != kDoor.y || gate.state != rr::Gate::kOpen) continue;
        pilot.select(others.empty() ? inside : others);
        pilot.click_cell(kRally);
    }
    return inside;
}

// Mission 4: the carrier of the prototype has to be the only one left of its convoy, and alive. Mine spreaders for the
// pulse guns of its escort until two are left, which stops it, then chain guns for the rest. Nothing goes after the
// carrier itself.
void ambush(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kChainGun = 0, kMines = 3, kMagneton = 5, kPulse = 9;
    for (int round = 0; round < 9000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        int guns = 0;
        for (const rr::Robot& r : pilot.world().robots()) guns += !r.dead && r.player == 1 && r.weapon == kPulse;
        const int weapon = guns > 2 ? kMines : kChainGun;
        const int cost = pilot.world().rules().cost(weapon, 0);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            weapon == kMines ? player.click(104, 334) : player.click(72, 64);
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const std::vector<size_t> inside = leave_the_base(pilot);
        // Each robot outside after the nearest of the escort it has a use for.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (std::count(inside.begin(), inside.end(), i)) continue;
            int enemy = -1;
            float best = 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || other.weapon == kMagneton) continue;
                if (r.weapon == kMines && (other.mine > 0 || (weapon == kMines && other.weapon != kPulse))) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty() || pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(20);
    }
}

// Mission 7: rocket launchers take the third base, which builds for the computer, and then what has come out through
// the gate. The computer's base lies behind that gate, which is open while a robot stands on the switch far south-west:
// one goes there, the others go through.
void storm(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRocketLauncher = 1;
    constexpr rr::Tile kSwitch{11, 40};
    const auto tile = [](const rr::Robot& r) {
        return rr::Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
    };
    const auto walled_in = [&](const rr::Robot& r) { return tile(r).x >= 28 && tile(r).y >= 33; };
    const auto to_switch = [&](const rr::Robot& r) {
        return std::abs(tile(r).x - kSwitch.x) + std::abs(tile(r).y - kSwitch.y);
    };
    for (int round = 0; round < 20000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(kRocketLauncher, 0);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(80, 160);  // the rocket launcher
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const int foe = pilot.world().base(2).standing ? 2 : 1;
        bool stray = false;  // an enemy is still on this side of the gate
        for (const rr::Robot& r : pilot.world().robots()) stray |= !r.dead && r.player != 0 && tile(r).y < 30;
        int keeper = -1;
        if (foe == 1 && !stray) {
            for (const size_t i : pilot.own()) {
                const rr::Robot& r = pilot.world().robots()[i];
                if (!walled_in(r) && (keeper < 0 || to_switch(r) < to_switch(pilot.world().robots()[keeper])))
                    keeper = static_cast<int>(i);
            }
            if (keeper >= 0) {
                const rr::Robot& k = pilot.world().robots()[keeper];
                if ((k.siege >= 0 || k.next < 0) && to_switch(k) > 0) {
                    pilot.select({static_cast<size_t>(keeper)});
                    pilot.click_cell(kSwitch);
                }
            }
        }
        const bool shut = keeper >= 0 && !pilot.world().gates()[0].open;
        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        for (const size_t i : pilot.own()) {
            if (static_cast<int>(i) == keeper) continue;
            const rr::Robot& r = pilot.world().robots()[i];
            const bool base = pilot.world().base(foe).standing;
            int enemy = -1;
            float best = base && !(stray && foe == 1) ? 700.0f * 700.0f : 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0 ? r.order != enemy : base && !(shut && !walled_in(r)) && r.siege != foe)
                wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                if (pilot.world().base(foe).standing) pilot.click_base(foe);
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(10);
    }
}

// Mission 9: the computer's robots take a fifth of every hit, run four times as fast as they look and do shoot at the
// base of the human. The alien bonuses lie in the open, so the first robot built, homing missiles on a spider with the
// power booster, fetches three of them: defense, speed and weapon. It then besieges the base of the computer, and once
// badly hurt waits north of its own base until the wave of a blown stage heals it. Oilers hold posts around the own
// base meanwhile (a robot in oil holds its fire), twelve at most: oil kills nothing, so whatever else is built is a
// rocket launcher. That wins 49 of 64 start times.
void hold_the_ring(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRocketLauncher = 1, kHoming = 2, kTwoLegs = 0, kSpider = 1, kBase = -1, kParty = -50, kRally = -60;
    static constexpr int kOiler = 4, kFirstOilers = 9, kMostOilers = 12;
    static constexpr float kLeash = 2400;                          // of an oiler's enemy from the own base
    constexpr rr::Tile kBonuses[] = {{22, 10}, {6, 23}, {21, 1}};  // defense, speed, weapon
    constexpr rr::Tile kBooster{203, 427};                         // the power booster on the build screen
    const rr::Tile home = pilot.world().base(0).at;
    const rr::Tile shelter{home.x, home.y - 4};
    std::vector<rr::Tile> posts;
    for (const rr::Tile d : {rr::Tile{-12, -1}, {12, -1}, {-9, -9}, {7, -7}, {0, -7}, {-12, 7}, {12, 7}, {-16, 0}})
        posts.push_back({std::clamp(home.x + d.x, 2, 47), std::clamp(home.y + d.y, 2, 47)});
    int built = 0, champion = -1;
    bool boosted = false, resting = false;  // boosted: the booster is switched on on the build screen
    std::set<size_t> marching;
    for (int round = 0; round < 30000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const auto next = [&] {
            if (built == 0) return kHoming;
            int oilers = 0;
            for (const size_t i : pilot.own()) oilers += pilot.world().robots()[i].weapon == kOiler;
            for (const rr::Order& order : pilot.world().orders(0)) oilers += order.weapon == kOiler;
            const bool oiler = oilers < kMostOilers && pilot.world().base(1).standing &&
                               (built < kFirstOilers || (built - kFirstOilers) % 4 != 3);
            return oiler ? kOiler : kRocketLauncher;
        };
        const auto affordable = [&] {
            return pilot.world().base(0).standing && pilot.world().orders(0).size() < 3 &&
                   pilot.world().funds(0) >= pilot.world().rules().cost(next(), next() == kOiler ? kTwoLegs : kSpider);
        };
        if (affordable()) {
            player.press(kSpaceKey);
            while (affordable()) {
                const int weapon = next();
                // only the champion is boosted
                if (boosted != (built == 0)) {
                    player.click(kBooster.x, kBooster.y);
                    boosted = !boosted;
                }
                if (weapon == kOiler)
                    player.click(153, 63);
                else if (weapon == kHoming)
                    player.click(94, 245);
                else
                    player.click(80, 160);
                if (weapon == kOiler)
                    player.click(502, 62);
                else
                    player.click(491, 150);
                player.press(kEnterKey);
                ++built;
            }
            player.press(kSpaceKey);
        }
        std::vector<size_t> mine = pilot.own();
        const bool stands = pilot.world().base(1).standing;
        const auto square = [](float x, float y) { return x * x + y * y; };
        const auto from_home = [&](const rr::Robot& r) {
            return square(r.x - (home.x * 200.0f + 100), r.y - (home.y * 200.0f + 100));
        };
        const auto oiled = [&](const rr::Robot& r) {
            for (const rr::Puddle& p : pilot.world().puddles())
                if (p.player == 0 && p.left > 90 && std::abs(int(p.x) / 200 - int(r.x) / 200) <= 1 &&
                    std::abs(int(p.y) / 200 - int(r.y) / 200) <= 1)
                    return true;
            return false;
        };
        // Who needs which order: by the enemy to attack, -1 for the base of the computer, below that for a place.
        std::map<int, std::vector<size_t>> wanted;
        if (champion < 0 && !mine.empty()) champion = static_cast<int>(mine.front());
        if (champion >= 0) {
            mine.erase(std::remove(mine.begin(), mine.end(), static_cast<size_t>(champion)), mine.end());
            const rr::Robot& c = pilot.world().robots()[champion];
            const auto walk_to = [&](rr::Tile to) {
                pilot.select({static_cast<size_t>(champion)});
                if (!pilot.mission().selected().empty()) pilot.click_cell(to);
            };
            if (!c.dead) {
                int step = 0;
                while (step < 3 && !(pilot.world().grid().at(kBonuses[step]) & rr::kBonusMask)) ++step;
                if (c.hp < 350) resting = true;
                if (c.hp >= 480) resting = false;
                if (resting) {
                    const int away = std::abs(int(c.x) / 200 - shelter.x) + std::abs(int(c.y) / 200 - shelter.y);
                    if ((c.next < 0 || c.siege >= 0 || c.order >= 0) && away > 1) walk_to(shelter);
                } else if (step < 3) {
                    if (c.next < 0 || round % 20 == 0) walk_to(kBonuses[step]);
                } else if (stands) {
                    if (c.siege != 1) wanted[kBase].push_back(static_cast<size_t>(champion));
                } else {
                    int enemy = -1;
                    float best = 1e12f;
                    for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                        const rr::Robot& other = pilot.world().robots()[e];
                        const float apart = square(other.x - c.x, other.y - c.y);
                        if (!other.dead && other.player != 0 && apart < best) best = apart, enemy = static_cast<int>(e);
                    }
                    if (enemy >= 0 && c.order != enemy) wanted[enemy].push_back(static_cast<size_t>(champion));
                }
            }
        }
        std::vector<size_t> oil, shooters;
        for (const size_t i : mine) (pilot.world().robots()[i].weapon == kOiler ? oil : shooters).push_back(i);
        // The rocket launchers march in parties of three or more.
        std::vector<size_t> waiting;
        for (const size_t i : shooters)
            if (!marching.count(i)) waiting.push_back(i);
        if (waiting.size() >= 3) marching.insert(waiting.begin(), waiting.end());
        float cx = 0, cy = 0;
        int n = 0;
        for (const size_t i : shooters)
            if (marching.count(i)) cx += pilot.world().robots()[i].x, cy += pilot.world().robots()[i].y, ++n;
        // Four oilers walk with them, while nine are left at home.
        std::vector<size_t> escorts;
        while (n > 0 && escorts.size() < 4 && oil.size() > kFirstOilers) {
            escorts.push_back(oil.back());
            oil.pop_back();
        }
        std::set<int> taken;  // one oiler to an enemy
        const auto pick = [&](const rr::Robot& me, const auto& accept) {
            int enemy = -1;
            float best = 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || taken.count(static_cast<int>(e)) || !accept(other)) continue;
                const float apart = square(other.x - me.x, other.y - me.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            return enemy;
        };
        for (size_t k = 0; k < oil.size(); ++k) {
            const rr::Robot& r = pilot.world().robots()[oil[k]];
            const int enemy = pick(r, [&](const rr::Robot& other) {
                return !oiled(other) && (!stands || from_home(other) < kLeash * kLeash);
            });
            if (enemy >= 0) {
                taken.insert(enemy);
                if (r.order != enemy) wanted[enemy].push_back(oil[k]);
                continue;
            }
            const int post = static_cast<int>(k % posts.size());
            if (r.next < 0 && std::abs(int(r.x) / 200 - posts[post].x) + std::abs(int(r.y) / 200 - posts[post].y) > 1)
                wanted[-2 - post].push_back(oil[k]);
        }
        for (const size_t i : escorts) {
            const rr::Robot& r = pilot.world().robots()[i];
            const int enemy = pick(r, [&](const rr::Robot& other) {
                return !oiled(other) && square(other.x - cx / n, other.y - cy / n) < 1600.0f * 1600;
            });
            if (enemy >= 0) {
                taken.insert(enemy);
                if (r.order != enemy) wanted[enemy].push_back(i);
            } else if (r.next < 0 && square(r.x - cx / n, r.y - cy / n) > 600.0f * 600) {
                wanted[kParty].push_back(i);
            }
        }
        for (const size_t i : shooters) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (!stands) {
                // With the base of the computer gone, what is left of it is hunted down.
                const int enemy = pick(r, [](const rr::Robot&) { return true; });
                if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
            } else if (marching.count(i)) {
                if (r.siege != 1) wanted[kBase].push_back(i);
            } else if (r.next < 0 && std::abs(int(r.y) / 200 - (home.y + 2)) + std::abs(int(r.x) / 200 - home.x) > 2) {
                wanted[kRally].push_back(i);
            }
        }
        for (const auto& [order, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (order < 0) {
                const rr::Tile to = order == kBase ? pilot.world().base(1).at
                                    : order == kParty
                                        ? rr::Tile{static_cast<int>(cx / n) / 200, static_cast<int>(cy / n) / 200}
                                    : order == kRally ? rr::Tile{home.x, home.y + 2}
                                                      : posts[-2 - order];
                const auto [x, y] = pilot.on_map(to.x * 200.0f + 100, to.y * 200.0f + 100);
                player.click(x, y);
            } else if (!pilot.world().robots()[order].dead) {
                pilot.scroll_to(pilot.world().robots()[order]);
                if (const auto at = pilot.point_on(order)) player.click(at->first, at->second);
            }
        }
        player.frames(8);
    }
}

// Mission 11: a cube unfolds only with the four cells around it free. Six chain guns stand beside the places where the
// computers send their cubes, which so stay folded and hold their fire; with their funds gone rocket launchers take
// their bases through the gates, each open while one stands on the switch outside. Then the cubes are let unfold one
// after the other.
void shut_the_cubes(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kChainGun = 0, kRocketLauncher = 1, kBlockers = 6, kAway = 11000, kStuck = 5000, kRest = 1500;
    constexpr rr::Tile kSwitch[4] = {{0, 0}, {23, 5}, {17, 15}, {20, 15}};
    constexpr rr::Tile kPosts[kBlockers] = {{18, 32}, {22, 32}, {23, 32}, {18, 34}, {22, 34}, {17, 32}};
    constexpr int kOrder[3] = {3, 2, 1};  // of the bases of the computers
    const auto tile = [](const rr::Robot& r) {
        return rr::Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
    };
    const auto steps = [&](const rr::Robot& a, const rr::Robot& b) {
        return std::abs(tile(a).x - tile(b).x) + std::abs(tile(a).y - tile(b).y);
    };
    const rr::Tile home = pilot.world().base(0).at;
    int built = 0, turn = 0, energy = 0, since = 0, back_until = 0;
    std::vector<size_t> block;
    for (int round = 0; round < 8000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        for (;;) {
            const int weapon = built < kBlockers ? kChainGun : kRocketLauncher;
            if (!pilot.world().base(0).standing || pilot.world().funds(0) < pilot.world().rules().cost(weapon, 0))
                break;
            player.press(kSpaceKey);
            if (weapon == kChainGun)
                player.click(70, 70);
            else
                player.click(80, 160);
            player.press(kEnterKey);
            player.press(kSpaceKey);
            ++built;
        }
        const std::vector<size_t> mine = pilot.own();
        const auto gone = [&](size_t i) { return pilot.world().robots()[i].dead; };
        block.erase(std::remove_if(block.begin(), block.end(), gone), block.end());
        for (const size_t i : mine)
            if (block.size() < kBlockers && std::find(block.begin(), block.end(), i) == block.end()) block.push_back(i);

        // The base to take; without damage to them for long something is in the way: home for a while, then the next.
        const int now = pilot.world().ticks();
        int foe = 0, left = 0;
        for (int k = 0; k < 3; ++k) {
            const int b = kOrder[(turn + k) % 3];
            const rr::MainBase& base = pilot.world().base(b);
            if (!base.standing) continue;
            if (foe == 0) foe = b;
            left += base.stages * 10000 + base.energy;
        }
        if (left != energy) energy = left, since = now;
        if (now - since > kStuck) since = back_until = now + kRest, ++turn;

        // With the computers out, one cube after the other: what stands beside it steps back, so that it unfolds, and
        // the others keep standing beside theirs.
        int cube = -1;
        for (size_t e = 0; foe == 0 && cube < 0 && e < pilot.world().robots().size(); ++e)
            if (!pilot.world().robots()[e].dead && pilot.world().robots()[e].player != 0) cube = static_cast<int>(e);
        std::vector<size_t> army;
        for (const size_t i : mine)
            if (cube >= 0 || (now > kAway && std::find(block.begin(), block.end(), i) == block.end()))
                army.push_back(i);
        for (size_t k = 0; foe > 0 && k < block.size(); ++k) {
            const rr::Robot& r = pilot.world().robots()[block[k]];
            if (r.next < 0 && tile(r) != kPosts[k]) {
                pilot.select({block[k]});
                pilot.click_cell(kPosts[k]);
            }
        }

        int keeper = -1;
        if (foe > 0 && army.size() > 1) {
            const auto far = [&](const rr::Robot& r) {
                return std::abs(tile(r).x - kSwitch[foe].x) + std::abs(tile(r).y - kSwitch[foe].y);
            };
            for (const size_t i : army)
                if (keeper < 0 || far(pilot.world().robots()[i]) < far(pilot.world().robots()[keeper]))
                    keeper = static_cast<int>(i);
            const rr::Robot& k = pilot.world().robots()[keeper];
            if ((k.siege >= 0 || k.next < 0) && far(k) > 0) {
                pilot.select({static_cast<size_t>(keeper)});
                pilot.click_cell(kSwitch[foe]);
            }
        }

        std::map<int, std::vector<size_t>> wanted;  // by the enemy to attack, -1 for the base
        for (const size_t i : army) {
            if (static_cast<int>(i) == keeper) continue;
            const rr::Robot& r = pilot.world().robots()[i];
            if (cube >= 0) {
                const rr::Robot& target = pilot.world().robots()[cube];
                bool holds = false;  // beside another cube that stays folded
                for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                    const rr::Robot& other = pilot.world().robots()[e];
                    holds |= static_cast<int>(e) != cube && !other.dead && other.player != 0 && other.shut() &&
                             steps(r, other) <= 1;
                }
                if (holds) continue;
                if (!target.shut()) {
                    if (r.order != cube) wanted[cube].push_back(i);
                } else if (steps(r, target) <= 2 && r.next < 0) {
                    pilot.select({i});
                    pilot.click_cell({tile(target).x - 4 + static_cast<int>(i % 9), tile(target).y - 4});
                }
                continue;
            }
            if (now < back_until) {
                if (r.next < 0 || r.siege >= 0) {
                    pilot.select({i});
                    pilot.click_cell({home.x - 4 + static_cast<int>(i % 9), home.y - 4});
                }
                continue;
            }
            int enemy = -1;
            float best = 700.0f * 700.0f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || other.shut()) continue;
                const float apart = (other.x - r.x) * (other.x - r.x) + (other.y - r.y) * (other.y - r.y);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            if (enemy >= 0) {
                if (r.order != enemy) wanted[enemy].push_back(i);
            } else if (foe > 0 && r.siege != foe) {
                wanted[-1].push_back(i);
            }
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                pilot.click_base(foe);
                continue;
            }
            if (pilot.world().robots()[enemy].dead) continue;
            pilot.scroll_to(pilot.world().robots()[enemy]);
            if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
        }
        player.frames(15);
    }
}

// Mission 12: a jet car of the computer keeps still while no robot of the human is within ten cells of it. The two
// force field heads go to places far apart whose beam crosses one, around the reach of all of them. Where there is no
// such line, a rocket launcher goes for one and so drives it on.
void corner_the_jets(Player& player) {
    Autopilot pilot{player, true};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr float kKeptFrom = 10.6f, kOnLine = 0.6f;  // cells
    constexpr float kLongest = 36;                      // from the post to the jet
    constexpr rr::Tile kWays[8] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}, {2, 1}, {1, 2}, {2, -1}, {1, -2}};
    constexpr rr::Tile kHome{20, 24};
    const auto tile = [](const rr::Robot& r) {
        return rr::Tile{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
    };
    const rr::Grid& grid = pilot.world().grid();
    const int width = grid.width;
    const uint32_t ground = rr::legs_mask(0) & ~(rr::kTaken | rr::kRobot);
    const auto open = [&](rr::Tile c) { return grid.inside(c) && (grid.at(c) & (ground | rr::kStatic)) == 0; };
    const auto index = [&](rr::Tile c) { return c.y * width + c.x; };
    std::vector<rr::Tile> jets;
    // The cheapest ways from a cell, a step within reach of a jet counting a hundredfold: the cost and the step before.
    struct Ways {
        std::vector<int> cost, before;
    };
    const auto ways = [&](rr::Tile from) {
        Ways found{std::vector<int>(width * grid.height, 1 << 30), std::vector<int>(width * grid.height, -1)};
        std::set<std::pair<int, int>> todo{{0, index(from)}};
        found.cost[index(from)] = 0;
        while (!todo.empty()) {
            const auto [cost, at] = *todo.begin();
            todo.erase(todo.begin());
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const rr::Tile to{at % width + dx, at / width + dy};
                    if ((dx == 0 && dy == 0) || !open(to) || !open({to.x - dx, to.y}) || !open({to.x, to.y - dy}))
                        continue;
                    const bool near = std::any_of(jets.begin(), jets.end(), [&](rr::Tile j) {
                        return std::hypot(float(to.x - j.x), float(to.y - j.y)) < kKeptFrom;
                    });
                    const int i = index(to), next = cost + (dx != 0 && dy != 0 ? 14 : 10) * (near ? 100 : 1);
                    if (next >= found.cost[i]) continue;
                    todo.erase({found.cost[i], i});
                    found.cost[i] = next, found.before[i] = at;
                    todo.insert({next, i});
                }
        }
        return found;
    };
    // The beam burns only along a free line.
    const auto clear = [&](rr::Tile from, rr::Tile to) {
        const int parts = 4 * std::max(std::abs(to.x - from.x), std::abs(to.y - from.y));
        for (int k = 0; k <= parts; ++k)
            if (!open({static_cast<int>(from.x + 0.5f + float(to.x - from.x) * k / parts),
                       static_cast<int>(from.y + 0.5f + float(to.y - from.y) * k / parts)}))
                return false;
        return true;
    };
    rr::Tile post[2]{};
    int target = -1, hp = 0, patience = 0, still = 0;
    std::set<std::pair<int, int>> tried;  // posts whose beam did nothing
    for (int round = 0; round < 2000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        std::vector<size_t> fields, rockets;
        for (const size_t i : pilot.own())
            (pilot.world().robots()[i].weapon == rr::kForceField ? fields : rockets).push_back(i);
        if (fields.size() < 2) break;
        jets.clear();
        bool moving = false;
        for (const rr::Robot& j : pilot.world().robots())
            if (!j.dead && j.player != 0) jets.push_back(tile(j)), moving |= j.next >= 0;
        still = moving ? 0 : still + 1;

        bool stale = target < 0 || pilot.world().robots()[target].dead;
        if (!stale) {
            const rr::Robot& jet = pilot.world().robots()[target];
            const rr::Tile at = tile(jet);
            const float dx = float(post[1].x - post[0].x), dy = float(post[1].y - post[0].y);
            stale = std::fabs((at.x - post[0].x) * dy - (at.y - post[0].y) * dx) / std::hypot(dx, dy) > kOnLine;
            const rr::Robot &first = pilot.world().robots()[fields[0]], &second = pilot.world().robots()[fields[1]];
            if (tile(first) == post[0] && tile(second) == post[1] && first.next < 0 && second.next < 0) {
                if (jet.hp < hp)
                    hp = jet.hp, patience = 0;
                else if (++patience > 12)
                    stale = true, tried.insert({index(post[0]), index(post[1])});
            }
        }
        if (stale && still > 3 && round % 8 == 0) {
            const Ways from[2] = {ways(tile(pilot.world().robots()[fields[0]])),
                                  ways(tile(pilot.world().robots()[fields[1]]))};
            float best = 1e18f;
            target = -1, patience = 0;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& jet = pilot.world().robots()[e];
                if (jet.dead || jet.player == 0) continue;
                const rr::Tile at = tile(jet);
                for (const rr::Tile way : kWays) {
                    const float unit = std::hypot(float(way.x), float(way.y));
                    const int near = static_cast<int>(std::ceil(kKeptFrom / unit));
                    const int far = static_cast<int>(kLongest / unit);
                    for (int back = near; back <= far; ++back) {
                        const rr::Tile behind{at.x - way.x * back, at.y - way.y * back};
                        if (!open(behind)) continue;
                        for (int ahead = near; ahead <= far; ++ahead) {
                            const rr::Tile beyond{at.x + way.x * ahead, at.y + way.y * ahead};
                            if (!open(beyond) || !clear(behind, beyond)) continue;
                            for (const bool turned : {false, true}) {
                                const rr::Tile one = turned ? beyond : behind, two = turned ? behind : beyond;
                                if (tried.count({index(one), index(two)})) continue;
                                const float cost = float(from[0].cost[index(one)]) + float(from[1].cost[index(two)]) +
                                                   (back + ahead) * unit;
                                if (cost < best)
                                    best = cost, target = static_cast<int>(e), hp = jet.hp, post[0] = one,
                                    post[1] = two;
                            }
                        }
                    }
                }
            }
            if (target < 0) tried.clear();
        }

        for (int k = 0; target >= 0 && k < 2; ++k) {
            const rr::Robot& r = pilot.world().robots()[fields[k]];
            const rr::Tile at = tile(r);
            if (at == post[k] || (r.next >= 0 && round % 4 != 0)) continue;
            // Three cells on along the way.
            const Ways way = ways(at);
            std::vector<int> path;
            for (int c = index(post[k]); c >= 0; c = way.before[c]) path.push_back(c);
            if (path.back() != index(at)) continue;
            const int next = path[path.size() > 4 ? path.size() - 4 : 0];
            pilot.select({fields[k]});
            pilot.click_cell({next % width, next / width});
        }
        // Without a line one rocket launcher drives a jet on, with one they are back where they started.
        if (round % 8 == 0 && still > 3 && !rockets.empty()) {
            if (target >= 0) {
                for (const size_t i : rockets)
                    if (const rr::Robot& r = pilot.world().robots()[i]; tile(r).y < kHome.y - 4 && r.next < 0) {
                        pilot.select({i});
                        pilot.click_cell(kHome);
                    }
            } else {
                for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                    if (pilot.world().robots()[e].dead || pilot.world().robots()[e].player == 0) continue;
                    pilot.select({rockets[0]});
                    if (pilot.mission().selected().empty()) break;
                    pilot.scroll_to(pilot.world().robots()[e]);
                    if (const auto at = pilot.point_on(static_cast<int>(e))) player.click(at->first, at->second);
                    break;
                }
            }
        }
        player.frames(10);
    }
}

// Mission 13: rail cars circle the base of the computer and run over what is on the track, and the rails are a tall
// wall no kangaroo gets past. Heat guided launchers on two legs wait south of the track and cross it three at a time
// right after a car has passed. There is no money beyond what lost robots pay back, so those waiting at home shoot at
// whatever comes near the own base.
// With the base of the computer gone, everybody goes after what is left, the erasers on the switches among them.
void slip_past_the_cars(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kHeatGuided = 2, kTwoLegs = 0, kWave = 3;
    constexpr rr::Tile kWait[] = {{26, 30}, {25, 30}, {27, 30}, {24, 30}, {28, 30}, {26, 31},
                                  {25, 31}, {27, 31}, {24, 31}, {28, 31}, {23, 30}, {29, 30}};
    std::set<size_t> sent;
    size_t next_cell = 0;
    const auto nearest_car = [&] {  // to where the track is crossed
        float best = 1e9f;
        for (const rr::Car& c : pilot.world().cars()) best = std::min(best, std::hypot(c.x - 5300.0f, c.y - 5700.0f));
        return best;
    };
    for (int round = 0; round < 16000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(kHeatGuided, kTwoLegs);
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= cost) {
            player.press(kSpaceKey);
            player.click(97, 246);  // the heat guided launcher
            player.click(502, 62);  // two legs
            while (pilot.world().funds(0) >= cost && pilot.world().base(0).standing) player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        std::vector<size_t> waiting, idle;
        int walking = 0, intruder = -1;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const float x = r.x / 200, y = r.y / 200;
            if (sent.count(i)) {
                if (r.siege != 1) idle.push_back(i);
            } else if (x > 22 && x < 31 && y > 29.4f && y < 33) {
                waiting.push_back(i);
            } else {
                ++walking;
                if (r.next >= 0) continue;
                pilot.select({i});
                if (!pilot.mission().selected().empty()) pilot.click_cell(kWait[next_cell++ % std::size(kWait)]);
            }
        }
        for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
            const rr::Robot& r = pilot.world().robots()[e];
            const rr::Tile home = pilot.world().base(0).at;
            if (!r.dead && r.player != 0 && std::hypot(r.x - home.x * 200.0f, r.y - home.y * 200.0f) < 2000)
                intruder = static_cast<int>(e);
        }
        const bool last = pilot.world().funds(0) < cost && pilot.world().orders(0).empty() && walking == 0;
        if (intruder >= 0 && !waiting.empty()) {
            pilot.select(waiting);
            pilot.scroll_to(pilot.world().robots()[intruder]);
            if (const auto at = pilot.point_on(intruder); at && !pilot.mission().selected().empty())
                player.click(at->first, at->second);
        } else if (!waiting.empty() && (waiting.size() >= kWave || last)) {
            pilot.select(waiting);
            const rr::Tile base = pilot.world().base(1).at;
            pilot.scroll_to(base.x * 200.0f + 100, base.y * 200.0f + 100);
            float before = nearest_car();
            for (int i = 0; i < 200; ++i) {
                player.frames(1);
                const float now = nearest_car();
                if (now > before && now > 250 && now < 700) break;
                before = now;
            }
            if (!pilot.mission().selected().empty()) {
                pilot.click_base();
                sent.insert(waiting.begin(), waiting.end());
            }
        }
        if (!idle.empty() && round % 3 == 0 && pilot.world().base(1).standing) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_base();
        }
        // Without its base what is left has to fall too: everybody goes after the closest one.
        if (const int enemy = pilot.world().base(1).standing ? -1 : pilot.next_enemy(); enemy >= 0) {
            std::vector<size_t> others;
            for (const size_t i : pilot.own())
                if (pilot.world().robots()[i].order != enemy) others.push_back(i);
            if (!others.empty()) {
                pilot.select(others);
                pilot.scroll_to(pilot.world().robots()[enemy]);
                if (const auto at = pilot.point_on(enemy); at && !pilot.mission().selected().empty())
                    player.click(at->first, at->second);
            }
        }
        player.frames(20);
    }
}

// Mission 14: a moat lies around the middle of the map and the base of the computer beyond it. Nukes on kangaroo legs,
// the fastest there are, walk to it one by one. Two force fields stay at home for whoever comes near; lost robots pay
// their price back, so the funds last. With the base gone, everything left goes after what is left.
void bomb_the_far_base(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kForceField = 6, kNuke = 7, kKangaroo = 2;
    std::set<size_t> sent;
    for (int round = 0; round < 8000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const bool far_base = pilot.world().base(1).standing;
        std::vector<size_t> home, fresh, idle;
        int guards = 0;
        for (const auto& order : pilot.world().orders(0)) guards += order.weapon == kForceField;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            if (r.weapon != kNuke || !far_base) home.push_back(i);
            if (r.weapon != kNuke)
                ++guards;
            else if (!sent.count(i))
                fresh.push_back(i);
            else if (r.siege != 1 && r.fuse <= 0)
                idle.push_back(i);
        }
        const int weapon = guards < 2 ? kForceField : kNuke, legs = guards < 2 ? 0 : kKangaroo;
        if (pilot.world().base(0).standing && pilot.world().funds(0) >= pilot.world().rules().cost(weapon, legs)) {
            player.press(kSpaceKey);
            if (weapon == kNuke) {
                player.click(184, 329);  // the nuke
                player.click(480, 247);  // the kangaroo legs
            } else {
                player.click(171, 246);  // the force field
                player.click(502, 62);   // two legs
            }
            player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        int intruder = -1;
        for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
            const rr::Robot& r = pilot.world().robots()[e];
            const rr::Tile at = pilot.world().base(0).at;
            if (!r.dead && r.player != 0 && (!far_base || std::hypot(r.x - at.x * 200.0f, r.y - at.y * 200.0f) < 800))
                intruder = static_cast<int>(e);
        }
        if (intruder >= 0 && round % 2 == 0) {
            std::vector<size_t> who;
            for (const size_t i : home)
                if (pilot.world().robots()[i].order != intruder) who.push_back(i);
            if (!who.empty()) {
                pilot.select(who);
                pilot.scroll_to(pilot.world().robots()[intruder]);
                if (const auto at = pilot.point_on(intruder); at && !pilot.mission().selected().empty())
                    player.click(at->first, at->second);
            }
        }
        if (far_base && !fresh.empty()) {
            pilot.select(fresh);
            if (!pilot.mission().selected().empty()) {
                pilot.click_base();
                sent.insert(fresh.begin(), fresh.end());
            }
        }
        if (far_base && !idle.empty() && round % 5 == 0) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_base();
        }
        player.frames(20);
    }
}

// Mission 15, with the three inventions of the professor bought before. Snails with heat guided rockets, one after the
// other, go north over the cell (18,5) and then at the base of the computer; an infector within reach comes first. The
// newest stays back, out of the waves of that base, and with the self repair lives to finish what is left.
void strike_first(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kHeatRocket = 2, kSnail = 7;
    const rr::Tile way{18, 5};
    const auto gap = [](const rr::Robot& r, float x, float y) { return std::hypot(r.x - x, r.y - y); };
    std::set<size_t> passed;  // who has been over the way
    for (int round = 0; round < 12000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const bool own_base = pilot.world().base(0).standing, far_base = pilot.world().base(1).standing;
        if (own_base && pilot.world().orders(0).empty() &&
            pilot.world().funds(0) >= pilot.world().cost(kHeatRocket, kSnail, -1)) {
            player.press(kSpaceKey);
            player.click(94, 245);   // the heat guided rocket
            player.click(547, 331);  // the snail
            player.press(kEnterKey);
            player.press(kSpaceKey);
        }
        const std::vector<size_t> mine = pilot.own();
        const size_t reserve = far_base && mine.size() > 1 ? mine.back() : pilot.world().robots().size();
        const rr::Tile home = pilot.world().base(0).at;
        // The enemy nearest a point, an infector from four times as far; who counts says `skip`.
        const auto nearest = [&](float x, float y, const auto& skip) {
            int enemy = -1;
            float best = 1e12f;
            for (size_t e = 0; e < pilot.world().robots().size(); ++e) {
                const rr::Robot& other = pilot.world().robots()[e];
                if (other.dead || other.player == 0 || skip(other)) continue;
                const float apart = gap(other, x, y) / (other.weapon == rr::kInfector ? 4 : 1);
                if (apart < best) best = apart, enemy = static_cast<int>(e);
            }
            return enemy;
        };
        // Who needs which order: by the enemy to attack, -1 for the base of the computer.
        std::map<int, std::vector<size_t>> wanted;
        for (const size_t i : mine) {
            const rr::Robot& r = pilot.world().robots()[i];
            const bool attacker = i != reserve;
            // With the own base gone the reserve holds still until something comes near.
            if (!attacker && !own_base &&
                nearest(r.x, r.y, [&](const rr::Robot& other) { return gap(other, r.x, r.y) >= 2000; }) < 0)
                continue;
            const int carrier = nearest(r.x, r.y, [&](const rr::Robot& other) {
                return other.weapon != rr::kInfector || gap(other, r.x, r.y) >= 600;
            });
            if (carrier >= 0) {
                if (r.order != carrier) wanted[carrier].push_back(i);
                continue;
            }
            if (attacker && far_base) {
                if (gap(r, way.x * 200.0f + 100, way.y * 200.0f + 100) < 500) passed.insert(i);
                if (passed.count(i)) {
                    if (r.siege != 1) wanted[-1].push_back(i);
                } else if (r.next < 0 || round % 40 == 0) {
                    pilot.select({i});
                    if (pilot.mission().selected().count(i)) pilot.click_cell(way);
                }
                continue;
            }
            const int enemy = nearest(r.x, r.y, [&](const rr::Robot& other) {
                return far_base && gap(other, home.x * 200.0f, home.y * 200.0f) >= 3000 && gap(other, r.x, r.y) >= 300;
            });
            if (enemy >= 0 && r.order != enemy) wanted[enemy].push_back(i);
        }
        // With the base of the computer gone, all take the same one.
        if (!far_base && !mine.empty()) {
            float x = 0, y = 0;
            for (const size_t i : mine) x += pilot.world().robots()[i].x, y += pilot.world().robots()[i].y;
            const int enemy = nearest(x / mine.size(), y / mine.size(), [](const rr::Robot&) { return false; });
            wanted.clear();
            for (const size_t i : mine)
                if (enemy >= 0 && pilot.world().robots()[i].order != enemy) wanted[enemy].push_back(i);
        }
        for (const auto& [enemy, robots] : wanted) {
            pilot.select(robots);
            if (pilot.mission().selected().empty()) continue;
            if (enemy < 0) {
                pilot.click_base();
            } else if (!pilot.world().robots()[enemy].dead) {
                pilot.scroll_to(pilot.world().robots()[enemy]);
                if (const auto at = pilot.point_on(enemy)) player.click(at->first, at->second);
            }
        }
        player.frames(20);
    }
}

// Mission 16: nothing hurts the three aliens, and they open the way themselves, both gates: the third one stops on the
// middle switch. Their rockets leave no robot alive beside them, so eight hover robots wait below the first gates and
// then in the lower left of the shown part. As the third alien comes down to the switches, all of them, still selected,
// dash to the super weapon: who stands there when the second gate opens wins. They are built well after the start:
// built at once, they are all shot.
void open_the_way(Player& player) {
    Autopilot pilot{player};
    pilot.stop_at_edge = true;  // the view is held to a part of the map, and every order would cost its 400 frames
    player.frames(511);
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRobots = 8;
    constexpr rr::Tile kWait{24, 60}, kStage{30, 87}, kGoal{39, 88};
    player.press(kSpaceKey);
    player.click(72, 64);    // the chain gun
    player.click(481, 247);  // the third chassis
    for (int i = 0; i < kRobots; ++i) player.press(kEnterKey);
    player.press(kSpaceKey);
    bool open = false, dash = false, gathered = false;
    for (int round = 0; round < 6000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        open = open || !(pilot.world().grid().at({40, 61}) & 0x800000);
        const rr::Robot* third = nullptr;
        for (const rr::Robot& r : pilot.world().robots())
            if (r.weapon == rr::kAlienHead) third = &r;
        dash = dash || (open && third && third->x >= 36 * 200 && third->y >= 69 * 200);
        const rr::Tile to = dash ? kGoal : open ? kStage : kWait;
        std::vector<size_t> idle;
        for (const size_t i : pilot.own()) {
            const rr::Robot& r = pilot.world().robots()[i];
            const rr::Tile at{static_cast<int>(r.x) / 200, static_cast<int>(r.y) / 200};
            if (r.next < 0 && std::abs(at.x - to.x) + std::abs(at.y - to.y) > (dash ? 0 : 4)) idle.push_back(i);
        }
        // All are selected while they wait below: when the dash starts, there is time for one click.
        if (dash) {
            if (!idle.empty()) pilot.click_cell(to);
        } else if (!idle.empty()) {
            pilot.select(idle);
            if (!pilot.mission().selected().empty()) pilot.click_cell(to);
        } else if (open && !gathered) {
            gathered = true;
            pilot.gather();
        }
        player.frames(open ? 10 : 120);
    }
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
    for (int i = 0; i < 5; ++i) player.click(200, 100);
    for (const char* words : wanted) {
        // An invention ("I:") is not picked from a list: he sells the next one he has.
        if (std::strncmp(words, "I:", 2) == 0) {
            const int money = player.game.menu().money();
            player.click(320, 170);
            player.click(200, 100);
            player.click(320, 120);  // agreed
            check(player.game.menu().money() < money, std::string("paid: ") + words);
            for (int i = 0; i < 3; ++i) player.click(200, 100);
            player.click(200, 250);  // the receipt
            player.click(200, 100);
            continue;
        }
        const bool booster = std::strncmp(words, "B:", 2) == 0;
        if (booster) words += 2;
        player.click(320, booster ? 120 : 145);  // a booster, or a base upgrade
        player.click(200, 100);
        int y = 72;
        bool listed = false;
        for (const rr::Choice& choice : player.game.menu().talk().choices) {
            listed = !choice.lines.empty() && choice.lines.front().find(words) != std::string::npos;
            if (listed) break;
            y += 24 + (static_cast<int>(choice.lines.size()) - 1) * 22;
        }
        check(listed, std::string("on his list: ") + words);
        const int before = player.game.menu().money();
        player.click(320, y);  // he names the price
        player.click(200, 100);
        player.click(320, 120);  // agreed
        check(player.game.menu().money() < before, std::string("paid: ") + words);
        player.click(200, 100);
    }
    player.click(320, 193);  // "never mind"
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
bool load_and_start(Player& player, int level, const std::vector<const char*>& shopping = {}) {
    for (int i = 0; i < 8; ++i) player.click(320, 440);
    player.click(530, 130);
    player.click(360, 435);
    player.click(200, 250);
    player.click(300, 120);  // load
    player.click(300, 165);
    player.doors();
    check(player.game.menu().level() == level && player.says("Mission"), "loaded");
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
bool save_after_the_second_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                   const std::wstring& shots) {
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots};
        if (!win_first_mission(player)) return false;
        save_won_mission(player, "ab");
        check(rr::read_save(folder, 3).has_value(), "the campaign is saved after mission 1");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 2)) return false;
    player.shot(L"m2-start");
    overrun(player, 700);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 2: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m2-won");
    save_won_mission(player, "cd");
    const auto saved = rr::read_save(folder, 3);
    check(player.says("Verlorene Robos") && game.menu().level() == 3, "the debriefing of the advisor");
    player.shot(L"m2-report");
    return saved && saved->variables.at("CURRENT_LEVEL") == 3;
}

// ... and mission 3, saved: mission 4 is next.
bool save_after_the_third_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                  const std::wstring& shots) {
    if (!save_after_the_second_mission(paks, renderer, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 3)) return false;
    player.shot(L"m3-start");
    // Its erasers sit on the defense bonuses and take a fifth: the army does not turn to them, it goes for the base.
    overrun(player, 0);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 3: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m3-won");
    save_won_mission(player, "ef");
    check(player.says("Verlorene Robos") && game.menu().level() == 4, "the debriefing of the advisor");
    return game.menu().level() == 4;
}

// ... and mission 4, saved: mission 5 is next. The fight wins about one start in three: the mine spreaders need no
// line of sight and now and then mine the carrier of the prototype. A lost try is loaded again, as in mission 15.
bool save_after_the_fourth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                   const std::wstring& shots) {
    if (!save_after_the_third_mission(paks, renderer, folder, shots)) return false;
    bool won = false;
    for (int attempt = 0; attempt < 12 && !won; ++attempt) {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots};
        if (!load_and_start(player, 4)) return false;
        player.shot(L"m4-start");
        for (int i = 0; i < 1200 && game.mission()->flying(); ++i) player.frames(1);
        player.frames(attempt * 37);
        ambush(player);
        const rr::World& world = *game.mission()->world();
        std::printf("mission 4: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
        if (world.outcome() != rr::Outcome::kWon) continue;
        player.shot(L"m4-won");
        save_won_mission(player, "gh");
        check(player.says("Verlorene Robos") && game.menu().level() == 5, "the debriefing of the advisor");
        won = game.menu().level() == 5;
    }
    check(won, "won by fighting within twelve tries, the next mission is up");
    return won;
}

// Mission 5: two legs do not get through the water between the bases. A robot walks against the fans over the switch,
// which keeps them blowing; rocket launchers step into the lane south of the western fan and are blown across. Over
// there they take the buzzers one by one, then the base.
void ride_the_wind(Player& player) {
    Autopilot pilot{player};
    for (int i = 0; i < 1200 && pilot.mission().flying(); ++i) player.frames(1);
    constexpr int kRocketLauncher = 1, kFourLegs = 1;
    constexpr rr::Tile kSwitch{22, 33}, kLane[] = {{6, 28}, {5, 28}};
    int keeper = -1;
    for (int round = 0; round < 30000 && pilot.world().outcome() == rr::Outcome::kRunning; ++round) {
        const int cost = pilot.world().rules().cost(kRocketLauncher, kFourLegs);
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
                pilot.click_base();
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
            if (!pilot.mission().selected().empty()) pilot.click_base();
        }
        player.frames(20);
    }
}

// ... and mission 5, saved: mission 6 is next.
bool save_after_the_fifth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                  const std::wstring& shots) {
    if (!save_after_the_fourth_mission(paks, renderer, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 5)) return false;
    player.shot(L"m5-start");
    ride_the_wind(player);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 5: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m5-won");
    save_won_mission(player, "ij");
    check(game.menu().level() == 6, "mission 6 is next");
    return game.menu().level() == 6;
}

// ... and mission 6, saved: mission 7 is next.
bool save_after_the_sixth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                  const std::wstring& shots) {
    if (!save_after_the_fifth_mission(paks, renderer, folder, shots)) return false;
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 6)) return false;
    player.shot(L"m6-start");
    outlive_the_base(player);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 6: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m6-won");
    save_won_mission(player, "kl");
    check(game.menu().level() == 7, "mission 7 is next");
    return game.menu().level() == 7;
}

// ... and missions 7 and 8, saved: mission 9 is next.
bool save_after_the_eighth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                   const std::wstring& shots) {
    if (!save_after_the_sixth_mission(paks, renderer, folder, shots)) return false;
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots};
        // A stronger and wider wave of the own base: the pilot wins fifteen times in sixteen, without it one in four.
        if (!load_and_start(player, 7, {"Wucht", "Reichweite der"})) return false;
        player.shot(L"m7-start");
        storm(player);
        const rr::World& world = *game.mission()->world();
        std::printf("mission 7: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
        check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
        if (world.outcome() != rr::Outcome::kWon) return false;
        player.shot(L"m7-won");
        save_won_mission(player, "mn");
        check(game.menu().level() == 8, "mission 8 is next");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 8)) return false;
    player.shot(L"m8-start");
    // The squads come to the base: its rocket launchers meet them there.
    overrun(player, 700, 2000);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 8: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m8-won");
    save_won_mission(player, "op");
    check(game.menu().level() == 9, "mission 9 is next");
    return game.menu().level() == 9;
}

// ... and missions 9 and 10, saved: mission 11 is next. Before mission 9 the professor's money goes into the base: four
// more upgrades make it last longer and build faster, and one booster arms the first robot.
bool save_after_the_tenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                  const std::wstring& shots) {
    if (!save_after_the_eighth_mission(paks, renderer, folder, shots)) return false;
    {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots};
        if (!load_and_start(
                player, 9,
                {"Produktionszeit", "Basisenergie", "Automatische Regeneration", "laden Spieler", "B:Feuerkraft"}))
            return false;
        player.shot(L"m9-start");
        hold_the_ring(player);
        const rr::World& world = *game.mission()->world();
        std::printf("mission 9: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
        check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
        if (world.outcome() != rr::Outcome::kWon) return false;
        player.shot(L"m9-won");
        save_won_mission(player, "qr");
        check(game.menu().level() == 10, "mission 10 is next");
    }
    rr::Game game(paks, renderer, folder);
    Player player{game, renderer, shots};
    if (!load_and_start(player, 10)) return false;
    player.shot(L"m10-start");
    // Rocket launchers on amphibian legs go straight through the deep water to the base of the computer, eight at a
    // time: one by one the erasers on the way take them.
    overrun(player, 0, 0, 5, 8);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 10: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "won by fighting, lost robots: " + std::to_string(world.losses()));
    if (world.outcome() != rr::Outcome::kWon) return false;
    player.shot(L"m10-won");
    save_won_mission(player, "st");
    check(game.menu().level() == 11, "mission 11 is next");
    return game.menu().level() == 11;
}

// ... and missions 11 and 12, saved: mission 13 is next. A try in which the last cube ends up beside a wall, where it
// cannot unfold, or the last jet cars stay out of reach of a beam, is loaded again, as a player would do, and started
// a little later.
bool save_after_the_twelfth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                    const std::wstring& shots) {
    if (!save_after_the_tenth_mission(paks, renderer, folder, shots)) return false;
    for (const int level : {11, 12}) {
        bool won = false;
        for (int attempt = 0; attempt < 8 && !won; ++attempt) {
            rr::Game game(paks, renderer, folder);
            Player player{game, renderer, shots};
            if (!load_and_start(player, level)) return false;
            player.shot(level == 11 ? L"m11-start" : L"m12-start");
            for (int i = 0; i < 1200 && game.mission()->flying(); ++i) player.frames(1);
            player.frames(attempt * 7);
            if (level == 11)
                shut_the_cubes(player);
            else
                corner_the_jets(player);
            const rr::World& world = *game.mission()->world();
            std::printf("mission %d: %d ticks, %d lost, %d\n", level, world.ticks(), world.losses(),
                        int(world.outcome()));
            if (world.outcome() != rr::Outcome::kWon) continue;
            player.shot(level == 11 ? L"m11-won" : L"m12-won");
            save_won_mission(player, level == 11 ? "uv" : "wx");
            won = game.menu().level() == level + 1;
        }
        check(won, "won by fighting within eight tries, the next mission is up");
        if (!won) return false;
    }
    return true;
}

// ... and missions 13 and 14, saved: mission 15 is next. A lost try is loaded again, as a player would do, and started
// a little later.
bool save_after_the_fourteenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                       const std::wstring& shots) {
    if (!save_after_the_twelfth_mission(paks, renderer, folder, shots)) return false;
    for (const int level : {13, 14}) {
        bool won = false;
        for (int attempt = 0; attempt < 8 && !won; ++attempt) {
            rr::Game game(paks, renderer, folder);
            Player player{game, renderer, shots};
            if (!load_and_start(player, level)) return false;
            player.shot(level == 13 ? L"m13-start" : L"m14-start");
            player.frames(attempt * 37);
            if (level == 13)
                slip_past_the_cars(player);
            else
                bomb_the_far_base(player);
            const rr::World& world = *game.mission()->world();
            std::printf("mission %d: %d ticks, %d lost, %d\n", level, world.ticks(), world.losses(),
                        int(world.outcome()));
            if (world.outcome() != rr::Outcome::kWon) continue;
            player.shot(level == 13 ? L"m13-won" : L"m14-won");
            save_won_mission(player, level == 13 ? "yz" : "ab");
            won = game.menu().level() == level + 1;
        }
        check(won, "won by fighting within eight tries, the next mission is up");
        if (!won) return false;
    }
    return true;
}

// ... and mission 15, saved: mission 16 is next. A lost try is loaded again, as a player would do, and started a little
// later.
bool save_after_the_fifteenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                                      const std::wstring& shots) {
    if (!save_after_the_fourteenth_mission(paks, renderer, folder, shots)) return false;
    bool won = false;
    for (int attempt = 0; attempt < 8 && !won; ++attempt) {
        rr::Game game(paks, renderer, folder);
        Player player{game, renderer, shots};
        if (!load_and_start(player, 15, {"I:weakest first", "I:shielded start", "I:self repair"})) return false;
        player.shot(L"m15-start");
        for (int i = 0; i < 1200 && game.mission()->flying(); ++i) player.frames(1);
        // The strike wins from about every second start time; a lost one is loaded again and started a little later.
        player.frames(attempt * 49);
        strike_first(player);
        const rr::World& world = *game.mission()->world();
        std::printf("mission 15: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
        if (world.outcome() != rr::Outcome::kWon) continue;
        player.shot(L"m15-won");
        save_won_mission(player, "cd");
        won = game.menu().level() == 16;
    }
    check(won, "won by fighting within eight tries, the next mission is up");
    return won;
}

// From the saved campaign after mission 15 to its end: the film before mission 16, the mission won by mouse and
// keyboard, the outro, the credits and the hideout that follows. No cheat and no state set.
void finish_the_campaign(const rr::PakSet& paks, rr::Renderer& renderer, const std::wstring& folder,
                         const std::wstring& shots, const std::wstring& films) {
    const bool filmed = rr::file_exists(films + L"/outro.avi");
    rr::Game game(paks, renderer, folder, films);
    Player player{game, renderer, shots};
    for (int i = 0; i < 3 && game.films(); ++i) player.press(re::kVkEscape);  // logos and intro
    check(load_and_start(player, 16), "mission 16 is loaded and started");
    if (!game.mission()) return;
    if (filmed) {
        check(game.films() && game.films()->name() == "aliens", "the film before the last mission");
        player.frames(3 * rr::kFramesPerSecond);
        player.shot(L"m16-film-aliens");
        player.press(re::kVkEscape);
    }
    open_the_way(player);
    const rr::World& world = *game.mission()->world();
    std::printf("mission 16: %d ticks, %d lost, %d\n", world.ticks(), world.losses(), int(world.outcome()));
    check(world.outcome() == rr::Outcome::kWon, "a robot reaches the super weapon");
    if (world.outcome() != rr::Outcome::kWon) return;
    player.shot(L"m16-won");
    player.press(kEnterKey);
    player.frames(20);
    player.shot(L"m16-doors");
    for (int i = 0; i < 200 && !game.films() && !game.credits(); ++i) player.frames(1);
    if (filmed) {
        check(game.films() && game.films()->name() == "outro", "the outro behind the doors");
        player.frames(3 * rr::kFramesPerSecond);
        player.shot(L"m16-film-outro");
        player.press(re::kVkEscape);
    }
    player.frames(1);
    check(game.credits() != nullptr, "then the credits");
    player.frames(10 * rr::kFramesPerSecond);
    player.shot(L"m16-credits");
    int frames = 0;
    while (game.credits() && ++frames < 600 * rr::kFramesPerSecond) player.frames(1);
    check(!game.credits(), "they come to their end");
    player.doors();
    check(!game.mission() && game.menu().level() == 17 && player.says("speichern"), "back in the hideout");
    player.click(200, 250);
    player.click(300, 168);  // no saving
    check(player.says("Verlorene Robos"), "the report of the advisor");
    player.click(116, 437);  // the representative
    check(player.says("Retter"), "her words on the end of the war");
    player.shot(L"m16-ending");
}

}  // namespace

// From the start of the program to the debriefing of the first mission, won by fighting: no cheat, no state set.
RE_TEST_DATA(autopilot_wins_the_first_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);

    rr::Game game(paks, *renderer, no_saves(L"rr-autopilot"));
    Player player{game, *renderer, shots};
    check(win_first_mission(player), "won by fighting");
    if (!game.mission() || game.mission()->world()->outcome() != rr::Outcome::kWon) return;
    player.shot(L"autopilot-won");
    player.press(kEnterKey);
    player.doors();
    player.click(200, 250);
    player.click(300, 168);  // no saving
    check(player.says("Verlorene Robos") && game.menu().level() == 2, "the debriefing of the advisor");
    player.shot(L"autopilot-report");
}

RE_TEST_DATA(autopilot_wins_the_second_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_second_mission(paks, *renderer, no_saves(L"rr-autopilot-2"), shots), "mission 3 is next");
}

RE_TEST_DATA(autopilot_wins_the_third_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_third_mission(paks, *renderer, no_saves(L"rr-autopilot-3"), shots), "mission 4 is next");
}

RE_TEST_DATA(autopilot_wins_the_fourth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_fourth_mission(paks, *renderer, no_saves(L"rr-autopilot-4"), shots), "mission 5 is next");
}

RE_TEST_DATA(autopilot_wins_the_sixth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_sixth_mission(paks, *renderer, no_saves(L"rr-autopilot-6"), shots), "mission 7 is next");
}

RE_TEST_DATA(autopilot_wins_the_seventh_and_eighth_missions) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_eighth_mission(paks, *renderer, no_saves(L"rr-autopilot-7"), shots), "mission 9 is next");
}

RE_TEST_DATA(autopilot_wins_the_ninth_to_sixteenth_missions_and_ends_the_campaign) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/autopilot-shots";
    rr::test::make_folder(shots);
    const std::wstring folder = no_saves(L"rr-autopilot-9");
    const bool saved = save_after_the_fifteenth_mission(paks, *renderer, folder, shots);
    check(saved, "mission 16 is next");
    const std::wstring films = rr::find_pak_folder(rr::test::widen(game_dir)) + L"/../PAK2";
    if (saved) finish_the_campaign(paks, *renderer, folder, shots, films);
}

RE_TEST_DATA(campaign_losing_the_last_mission_plays_its_film) {
    const std::wstring data = rr::find_pak_folder(rr::test::widen(game_dir));
    const rr::PakSet paks(data);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    const std::wstring folder = no_saves(L"rr-lost-16");
    check(rr::write_save(folder, 3, {"ef", 0, 100, {{"CURRENT_LEVEL", 16}}}), "written");
    const std::wstring films = data + L"/../PAK2";
    if (!rr::file_exists(films + L"/outro2.avi")) return;
    rr::Game game(paks, *renderer, folder, films);
    Player player{game, *renderer, shots};
    for (int i = 0; i < 3 && game.films(); ++i) player.press(re::kVkEscape);
    check(load_and_start(player, 16) && game.films(), "started, behind the film of the aliens");
    if (!game.mission()) return;
    player.press(re::kVkEscape);
    player.cheat('L', 'S');
    player.press(kEnterKey);
    for (int i = 0; i < 200 && !game.films(); ++i) player.frames(1);
    check(game.films() && game.films()->name() == "outro2", "the film of the lost war");
    player.frames(3 * rr::kFramesPerSecond);
    player.shot(L"m16-film-outro2");
    player.press(re::kVkEscape);
    player.doors();
    check(!game.films() && game.mission() && game.mission()->world()->outcome() == rr::Outcome::kRunning,
          "the mission starts again");
}

RE_TEST_DATA(autopilot_wins_the_fifth_mission) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring shots = rr::test::exe_folder() + L"/end-shots";
    rr::test::make_folder(shots);
    check(save_after_the_fifth_mission(paks, *renderer, no_saves(L"rr-autopilot-5"), shots), "mission 6 is next");
}

// A booster is bought by input through the professor's talk, saved, loaded and built into a robot.
RE_TEST_DATA(campaign_booster_is_bought_saved_loaded_and_built) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring folder = no_saves(L"rr-booster");
    const std::wstring shots = rr::test::exe_folder() + L"/shop-shots";
    rr::test::make_folder(shots);
    constexpr unsigned kBought = 1u << rr::kPowerBooster;
    {
        rr::Game game(paks, *renderer, folder);
        Player player{game, *renderer, shots};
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
        player.shot(L"list");
        player.click(320, 222);  // "???"
        check(choices().size() == 10, "takes no click");
        player.click(320, 122);
        check(player.says("$1 000 000"), "he names his price");
        player.shot(L"price");
        player.click(200, 100);
        player.click(320, 120);  // agreed
        check(game.menu().money() == 1500000 && game.menu().boosters() == kBought, "paid and owned");
        player.shot(L"bought");
        player.click(200, 100);  // "it is yours"
        player.click(320, 125);
        player.click(200, 100);
        check(choices().size() == 10 && choices()[2].disabled, "not sold twice");
        player.shot(L"list-owned");
        player.click(320, 296);  // "let it be"
        player.click(320, 190);  // and go
        check(!game.menu().talk().shown, "the professor is done");

        player.click(237, 437);  // the spy
        player.click(200, 100);
        player.click(320, 144);  // information
        check(player.says("000 ist cool"), "he names his price");
        player.shot(L"spy-price");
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
    Player player{game, *renderer, shots};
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
    player.shot(L"build-hover");
    player.click(203, 427);
    check(game.mission()->chosen_booster() == rr::kPowerBooster, "chosen");
    player.shot(L"build-chosen");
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
    const rr::PakSet paks(rr::find_pak_folder(rr::test::widen(game_dir)));
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring folder = no_saves(L"rr-camouflage");
    const std::wstring shots = rr::test::exe_folder() + L"/shop-shots";
    rr::test::make_folder(shots);
    // The maximum defense booster and its three parts: the camouflage is sold to who has exactly one maximum.
    constexpr int kDefense = 1 << 0 | 1 << 1 | 1 << 5 | 1 << 8, kMoney = 20000000;
    check(rr::write_save(folder, 3, {"camo", 0, kMoney, {{"CURRENT_LEVEL", 15}, {"BOOSTERS", kDefense}}}), "written");
    rr::Game game(paks, *renderer, folder);
    Player player{game, *renderer, shots};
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
    player.shot(L"camouflage-chosen");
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
    const std::wstring data = rr::find_pak_folder(rr::test::widen(game_dir));
    const rr::PakSet paks(data);
    const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
    const std::wstring folder = no_saves(L"rr-start");
    const std::wstring shots = rr::test::exe_folder() + L"/start-shots";
    rr::test::make_folder(shots);
    const std::wstring films = data + L"/../PAK2";
    const bool filmed = rr::file_exists(films + L"/topware.avi");

    rr::Game first(paks, *renderer, folder, films);
    Player player{first, *renderer, shots};
    check(first.menu().last_side() == 0 && !first.doors(), "the first start has no side and no doors");
    if (filmed) {
        // topware 3 s, logo 3 s, then the title film of 15 s.
        const std::array<std::pair<const wchar_t*, const char*>, 3> logos = {
            {{L"1-topware", "topware"}, {L"2-metropolis", "logo"}, {L"3-title", "rr-logo"}}};
        for (const auto& [name, film] : logos) {
            while (first.films() && first.films()->name() != film) player.frames(1);
            player.frames(name[0] == L'3' ? 11 * rr::kFramesPerSecond : 2 * rr::kFramesPerSecond);
            player.shot(name);
        }
        player.press(re::kVkEscape);
        check(first.films() && first.films()->name() == "intro0", "then the intro");
        player.press(re::kVkEscape);
        check(!first.films(), "over");
    }
    player.shot(L"4-president");
    for (int i = 0; i < 8; ++i) player.click(320, 440);
    check(first.menu().screen() == rr::Menu::Screen::kChoose && first.menu().last_side() == 0, "the choice");
    player.shot(L"5-choose");
    player.click(530, 370);  // Terraflux
    check(first.menu().last_side() == 2, "chosen and to be remembered");
    player.shot(L"6-representative");

    for (int side = 1; side <= 2; ++side) {
        rr::Game later(paks, *renderer, folder, {}, side);
        Player back{later, *renderer, shots};
        check(later.doors() && later.menu().screen() == rr::Menu::Screen::kTalk && later.menu().side() == side - 1 &&
                  later.menu().talk().choices.size() == 5,
              "a later start: the main menu of the side behind the doors");
        back.shot(L"7-doors-shut");
        back.frames(8);
        back.shot(L"8-doors-opening");
        back.doors();
        back.shot(side == 1 ? L"9-main-menu-red-star" : L"9-main-menu-terraflux");
    }

    // "New campaign", "yes": the doors shut, darken, and the intro and the president follow.
    rr::Game again(paks, *renderer, folder, films, 1);
    Player restart{again, *renderer, shots};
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
    restart.shot(L"10-doors-darkening");
    check(again.doors() && !again.films(), "still dark doors");
    restart.doors();
    if (filmed) {
        check(again.films() && again.films()->name() == "intro0", "the intro, without the logos");
        restart.frames(5 * rr::kFramesPerSecond);
        restart.shot(L"11-intro");
        restart.press(re::kVkEscape);
        check(!again.films(), "over");
    }
    check(again.menu().screen() == rr::Menu::Screen::kIntro, "the president");
}
