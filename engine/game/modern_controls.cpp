// The optional modern controls of a mission, which the original has not: what the mouse and the keys of the set do
// instead of the original's, the attack-move and their list behind F1. The keys that move the view: controls_of().
#include <algorithm>

#include "game/mission.h"
#include "re/key_names.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr float kTurnPerPixel = 0.25f;   // of the middle button, in 256ths of a turn
constexpr float kTiltPerPixel = 0.125f;  // the pitch has only 25 steps
constexpr int kTipOfMap = 604;           // of lang.ini, gone with the next button

}  // namespace

bool Mission::modern_input(World& world, const Event& event, const std::set<int>& held) {
    // The end of a drag counts on the build screen too, all else there is that screen's.
    if (event.type == Event::Type::kMiddleRelease || event.type == Event::Type::kBlur) {
        turning_ = false;
        if (event.type == Event::Type::kBlur) arming_ = false;
        return event.type == Event::Type::kMiddleRelease;
    }
    if (building_) return false;
    const auto cell_of = [&](const std::array<float, 2>& at) {
        return Tile{static_cast<int>(at[0] / kCell), static_cast<int>(at[1] / kCell)};
    };
    const auto enemy_at = [&]() -> std::optional<size_t> {
        const std::optional<size_t> hit = robot_at(world, event.x, event.y);
        return hit && world.robots()[*hit].player != world.human() ? hit : std::nullopt;
    };
    const auto jump = [&](const std::array<float, 2>& to) {
        camera_.x = to[0], camera_.y = to[1];
        flight_ = 1;
    };
    switch (event.type) {
        case Event::Type::kWheel:
            if (!flying()) zoom(static_cast<float>(event.key) / 120);
            return true;
        case Event::Type::kMiddleClick:
            turning_ = true;
            turn_x_ = event.x, turn_y_ = event.y;
            return true;
        case Event::Type::kMove:
            if (turning_ && !flying() && event.x >= 0) {
                orbit(static_cast<float>(turn_x_ - event.x) * kTurnPerPixel,
                      static_cast<float>(turn_y_ - event.y) * kTiltPerPixel);
                turn_x_ = event.x, turn_y_ = event.y;
            }
            return false;  // the pointer moves on, and a frame drawn with the left button too
        case Event::Type::kClick: {
            const auto on_map = on_minimap(event.x, event.y);
            if (!arming_) {
                if (on_map) jump(*on_map);
                return on_map.has_value();
            }
            arming_ = false;
            if (on_map) {
                attack_move(world, cell_of(*on_map));
            } else if (const auto enemy = enemy_at(); enemy && own_selected(world)) {
                attack_selected(world, *enemy);
            } else if (const std::optional<Tile> cell = ground_cell(event.x, event.y)) {
                attack_move(world, *cell);
            }
            return true;
        }
        case Event::Type::kRightClick: {
            if (hint_ == kTipOfMap) hint_ = 0;
            if (std::exchange(arming_, false)) return true;
            const auto on_map = on_minimap(event.x, event.y);
            if (!own_selected(world)) {
                if (on_map)
                    jump(*on_map);
                else
                    selected_.clear();
            } else if (on_map) {
                send(world, cell_of(*on_map));
            } else if (const auto enemy = enemy_at()) {
                attack_selected(world, *enemy);
            } else if (!robot_at(world, event.x, event.y)) {
                const std::optional<Tile> cell = ground_cell(event.x, event.y);
                if (cell && send(world, *cell)) sound(mark_red_ ? "set-enmy" : "go-there");
            }
            return true;
        }
        case Event::Type::kKey:
            if (event.key == modern_.screenshot) {
                picture_due_ = true;
            } else if (event.key == modern_.attack_move) {
                arming_ = own_selected(world);
            } else if (event.key >= '1' && event.key <= '6' && held.count(re::kVkControl) != 0) {
                group(world, static_cast<size_t>(event.key - '1'), true);
            } else {
                // The keys that move the view are no commands of the original (D would take a picture).
                return event.key == modern_.up || event.key == modern_.left || event.key == modern_.down ||
                       event.key == modern_.right;
            }
            return true;
        default:
            return false;
    }
}

void Mission::attack_move(World& world, Tile cell) {
    if (!send(world, cell)) return;
    mark_red_ = true;
    sound("set-enmy");
    for (const size_t i : selected_)
        if (world.robots()[i].player == world.human() && !world.robots()[i].dead) marches_[i] = {cell};
}

// With the orders a player has, too: an attack on what the head aims at, and once that is over the move again.
void Mission::march(World& world) {
    for (auto it = marches_.begin(); it != marches_.end();) {
        const size_t i = it->first;
        March& march = it->second;
        const Robot& robot = world.robots()[i];
        bool done = robot.dead;
        if (done) {
        } else if (march.fighting) {
            if (robot.order < 0) {
                march.fighting = false;
                done = !world.move(i, march.to);
            }
        } else if (robot.aim >= 0) {
            march.fighting = world.attack(i, static_cast<size_t>(robot.aim));
        } else {
            done = robot.next < 0 && robot.route.empty();  // arrived
        }
        it = done ? marches_.erase(it) : std::next(it);
    }
}

void Mission::draw_modern_help(float x, float y, float scale) {
    const auto name = [](int vk) { return std::string(re::key_name(vk)); };
    const auto keys =
        name(modern_.up) + " " + name(modern_.left) + " " + name(modern_.down) + " " + name(modern_.right);
    const std::pair<std::string, std::string> rows[] = {{keys, "move the view"},
                                                        {"Wheel", "zoom"},
                                                        {"Middle button", "turn and tilt"},
                                                        {"Left button", "select"},
                                                        {"Right button", "move or attack"},
                                                        {name(modern_.attack_move) + ", left button", "attack-move"},
                                                        {"Ctrl+1 to 6", "keep a group"},
                                                        {"1 to 6", "the group"},
                                                        {"Space", "build"},
                                                        {"P", "pause"},
                                                        {name(modern_.screenshot), "screenshot"},
                                                        {"F, M", "smooth textures, mip-maps"},
                                                        {"Esc", "menu"}};
    int row = 40;
    for (const auto& [key, does] : rows) {
        write(red_, x, y, scale, 180 - red_.font->width(key), row, key);
        write(yellow_, x, y, scale, 190, row + 1, does);
        row += 20;
    }
}

}  // namespace rr
