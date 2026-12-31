// The autopilot of the campaigns: it plays through the events a player makes, mouse and keyboard only, with
// no cheat and no state set. The tests and the recording (app/showcase.h) drive the same one.
#pragma once
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "assets/pak.h"
#include "game/game.h"
#include "game/preview.h"
#include "gfx/image.h"
#include "gfx/renderer.h"
#include "platform/window.h"
#include "re/vk.h"

namespace rr::pilot {

// Who watches the run. Every member may stay empty.
struct Watch {
    std::function<void(bool ok, const std::string& what)> check;  // every claim the pilot makes about its run
    std::function<void(const std::string& line)> report;          // the end of each mission
    std::function<void(rr::Game& game)> frame;                    // after every frame of the game
    std::function<void(const std::string& step)> step;            // what the pilot does now, lines split by '\n'
    std::function<void(bool on)> rehearse;  // set by who shows only winning tries: what comes while on is not shown
    int read = 0;                           // frames a dialog stays after a click, for someone who reads along
    bool whole_films = false;               // the films of the campaign run to their end instead of being skipped

    void claim(bool ok, const std::string& what) const {
        if (check) check(ok, what);
    }
    void say(const std::string& line) const {
        if (report) report(line);
    }
    void now(const std::string& what) const {
        if (step) step(what);
    }
};

constexpr int kRedStar = 0, kTerraflux = 1;  // the sides, as rr::Menu::side() counts them
constexpr int kShiftKey = 0x10, kReturn = 0x0D;
constexpr int kSpaceKey = 0x20, kEnterKey = 0x0D;
constexpr int kLeftKey = 0x25, kUpKey = 0x26, kRightKey = 0x27, kDownKey = 0x28;

struct Player {
    rr::Game& game;
    rr::Renderer& renderer;
    std::string shots;  // empty: no pictures
    const Watch& watch;

    void send(rr::Event::Type type, int x, int y, int key) { game.input({type, x, y, key}); }
    void frames(int count) {
        for (int i = 0; i < count; ++i) {
            game.frame();
            if (watch.frame) watch.frame(game);
        }
    }
    // A click and a frame; the pointer then rests out of the way of the answers.
    void click(int x, int y) {
        send(rr::Event::Type::kClick, x, y, 0);
        send(rr::Event::Type::kRelease, x, y, 0);
        send(rr::Event::Type::kMove, 600, 300, 0);
        frames(1);
        pause();
    }
    // In a dialog of the menu: time to read it.
    void pause() {
        if (watch.read && !game.mission() && !game.doors()) frames(watch.read);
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
    void shot(const char* name) {
        if (shots.empty()) return;
        rr::Image picture;
        renderer.begin_frame(640, 480, 0);
        game.draw();
        renderer.end_frame(&picture);
        watch.claim(rr::write_png(shots + "/" + name + ".png", picture), "picture written");
    }
    std::string said() const {
        std::string out;
        for (const std::string& line : game.menu().talk().caption) out += line + "\n";
        for (const rr::Choice& choice : game.menu().talk().choices)
            for (const std::string& line : choice.lines) out += line + "\n";
        return out;
    }
    bool says(const char* text) const { return said().find(text) != std::string::npos; }

    // The choice of the leader: Red Star at the top right, Terraflux below.
    void choose_side(int side) { click(530, side == kRedStar ? 130 : 370); }
    // As tools/oracle/scenarios/briefing.txt and briefing-b.txt do it: the talk of the president, the side, the
    // briefing, start.
    void to_the_first_mission(int side = kRedStar) {
        for (int i = 0; i < 8; ++i) click(320, 440);
        choose_side(side);
        brief_and_start(side);
    }
    void brief_and_start(int side = kRedStar) {
        if (side == kTerraflux) {
            click(200, 250);
            click(300, 144);
            click(200, 250);
            click(300, 125);
            click(200, 250);
            click(300, 118);                              // "What is my first task?"
            for (int i = 0; i < 6; ++i) click(200, 250);  // the views of b-01 and what she adds
            click(300, 144);                              // "Let us start"
            click(200, 250);
            return;
        }
        for (int i = 0; i < 3; ++i) click(200, 250);
        click(300, 169);
        click(200, 300);
        click(380, 141);
        for (int i = 0; i < 4; ++i) click(200, 250);
        click(300, 169);
        click(200, 250);
    }
};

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
    // A click on a robot, wherever it is: the selection attacks it.
    void click_robot(size_t robot) {
        scroll_to(world().robots()[robot]);
        if (const auto at = point_on(robot)) player.click(at->first, at->second);
    }
    // A click on the base of the computer, or beside it, where no robot is in the way.
    void click_base(int owner) {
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
        for (const auto& [dx, dy] : {std::pair{100, 100}, {50, 50}, {150, 50}, {50, 150}, {150, 150}}) {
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
            if (!world().robots()[i].dead && world().robots()[i].player == world().human()) out.push_back(i);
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
            if (r.dead || r.player == world().human()) continue;
            const float d = (r.x - x) * (r.x - x) + (r.y - y) * (r.y - y);
            if (best < 0 || d < nearest) best = static_cast<int>(i), nearest = d;
        }
        return best;
    }
};

// The first mission of a new campaign, from the start of the program.
bool win_first_mission(Player& player);
// Mission 4, once loaded and past the flight of the camera.
void ambush(Player& player);
void save_won_mission(Player& player, const char* name);
void buy_upgrades(Player& player, const std::vector<const char*>& wanted);
bool choose(Player& player, const char* words);
bool load_and_start(Player& player, int level, const std::vector<const char*>& shopping = {}, int side = kRedStar);

// The campaign, each step on the saved games in `folder` (slot 3), pictures of it into `shots` unless empty.
bool save_after_the_second_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots);
bool save_after_the_third_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots);
bool save_after_the_fourth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots);
bool save_after_the_fifth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots);
bool save_after_the_sixth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                  const std::string& folder, const std::string& shots);
bool save_after_the_eighth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                   const std::string& folder, const std::string& shots);
bool save_after_the_fifteenth_mission(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch,
                                      const std::string& folder, const std::string& shots);
// From the save after mission 15 to the end: the film before mission 16, the mission, the outro, the credits and the
// hideout. `films` is the folder of the .avi files, without them the run goes on as GOG's version does.
void finish_the_campaign(const rr::PakSet& paks, rr::Renderer& renderer, const Watch& watch, const std::string& folder,
                         const std::string& shots, const std::string& films);

}  // namespace rr::pilot
