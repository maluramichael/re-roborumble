// The commands of the player in a mission: selecting, sending and grouping robots, and what shows it on screen. The
// rules are those of rr_soft.exe (docs/exploration.md, "Auswählen und befehlen").
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "assets/picture.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/mission.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr int kTolerance = 60;       // adjust.ini: click_tollerancy, pixels the mouse moves before it draws a frame
constexpr int kMarkFrames = 5;       // click_mark_timeout
constexpr float kMarkLift = 4;       // click_mark_level, above the ground
constexpr float kMarkSize = 7;       // click_mark_scale
constexpr int kMarkStart = 6;        // click_mark_start
constexpr int kMarkAlpha = 400;      // click_mark_blend_start
constexpr int kMarkFade = 120;       // click_mark_blend_speed
constexpr float kRobotRadius = 100;  // half the side of the box of a robot, in world units
constexpr int kTooltipFrames = 45;   // pointed_timeout, 750 ms

// The keys that change what the mouse and the digits do.
constexpr int kShift = 0x10, kControl = 0x11, kSpace = 0x20;

}  // namespace

void Mission::load_commands(const PakSet& paks) {
    if (!world_) return;
    Image dim{640, 480, std::vector<uint32_t>(static_cast<size_t>(640) * 480, 0)};
    for (size_t i = 0; i < dim.pixels.size(); ++i)
        if ((i % 640 + i / 640) % 2 == 0) dim.pixels[i] = 0xFF000000u;
    dim_texture_ = renderer_.add_texture(dim);
    for (int i = 0; i < 4; ++i) {
        Image image = decode_pcx(paks.read("effect/mouse" + std::to_string(i + 1) + ".pcx"));
        make_transparent(image, 0);
        pointers_[i] = renderer_.add_texture(image);
    }
    for (int i = 0; i < 2; ++i) {
        marks_[i] = make_batch(renderer_, decode_3df(paks.read(i ? "effect/click_r.3df" : "effect/click_g.3df")));
        marks_[i].adding = true;
    }
    white_ = renderer_.add_texture({1, 1, {0xFFFFFFFFu}});
    yellow_bar_ = renderer_.add_texture({1, 1, {0xFFFFFF00u}});
    // reflux.ini [Players]: BoundColor1 = 255,0,0 and so on.
    const auto colours = ini_values(paks.read("reflux.ini"), "Players");
    for (int player = 0; player < kPlayers; ++player)
        for (int fill = 0; fill < 2; ++fill) {
            const auto found = colours.find((fill ? "FillColor" : "BoundColor") + std::to_string(player + 1));
            unsigned r = 255, g = 255, b = 255;
            if (found != colours.end()) std::sscanf(found->second.c_str(), "%u,%u,%u", &r, &g, &b);
            colours_[player][fill] = renderer_.add_texture({1, 1, {0xFF000000u | r << 16 | g << 8 | b}});
            if (fill) fill_[player] = r << 16 | g << 8 | b;
        }
    load_minimap();
}

float Mission::height_at(float x, float y) const {
    const float cx = std::min(std::max(x / kCell, 0.0f), width_ - 0.001f);
    const float cy = std::min(std::max(y / kCell, 0.0f), height_ - 0.001f);
    const int column = static_cast<int>(cx), row = static_cast<int>(cy);
    const float fx = cx - column, fy = cy - row;
    const float* upper = &scene_.heights.at(static_cast<size_t>(row) * (width_ + 1) + column);
    const float* lower = upper + width_ + 1;
    return (upper[0] * (1 - fx) + upper[1] * fx) * (1 - fy) + (lower[0] * (1 - fx) + lower[1] * fx) * fy;
}

std::optional<Tile> Mission::ground_cell(int x, int y) const {
    const Ray ray = ray_through(camera_, map_view(0, 0, 1), static_cast<float>(x), static_cast<float>(y));
    if (ray.step[2] >= 0) return std::nullopt;
    // From just above the highest ground, in steps of 5 units down, to where the line meets the ground.
    for (float t = (1 - ray.from[2]) / ray.step[2];; t += -5 / ray.step[2]) {
        const float wx = ray.from[0] + t * ray.step[0], wy = ray.from[1] + t * ray.step[1];
        const float wz = ray.from[2] + t * ray.step[2];
        if (wz > height_at(wx, wy) && wz > -400) continue;
        if (wx < 0 || wy < 0 || wx >= width_ * kCell || wy >= height_ * kCell) return std::nullopt;
        return Tile{static_cast<int>(wx / kCell), static_cast<int>(wy / kCell)};
    }
}

// A square about the middle of the robot, as large as 100 units are at its distance.
std::optional<Box> Mission::box_of(const Robot& robot) const {
    const View view = map_view(0, 0, 1);
    const std::array<float, 3> at = project(camera_, view, robot.x, robot.y, pose(robot).second);
    if (at[2] < kNearDepth) return std::nullopt;
    // The box of the original lies a pixel left and half a pixel above the middle of the drawn robot, measured on its
    // pictures.
    const int x = static_cast<int>(std::lround(at[0] - 1)), y = static_cast<int>(std::lround(at[1] - 0.5f));
    const int r = static_cast<int>(std::lround(view.lens() * kRobotRadius / at[2]));
    if (x + r < 0 || y + r < 0 || x - r >= picture_width_ || y - r >= picture_height_) return std::nullopt;
    return Box{x - r, y - r, x + r, y + r};
}

// The newest robot first, as in the list of the original.
std::optional<size_t> Mission::robot_at(const World& world, int x, int y) const {
    const std::vector<Robot>& robots = world.robots();
    for (size_t i = robots.size(); i-- > 0;) {
        if (robots[i].dead) continue;
        const std::optional<Box> box = box_of(robots[i]);
        if (box && box->x1 < x && x < box->x2 && box->y1 < y && y < box->y2) return i;
    }
    return std::nullopt;
}

bool Mission::own_selected(const World& world) const {
    return std::any_of(selected_.begin(), selected_.end(),
                       [&](size_t i) { return world.robots()[i].player == world.human() && !world.robots()[i].dead; });
}

// An enemy can be selected too, to look at it; own and enemy robots do not mix unless own ones were there first. A
// click on an enemy with own robots selected also sends them to attack it. With the modern controls the left button
// orders nothing: it selects, and on empty ground it deselects.
void Mission::click(World& world, int x, int y, bool ctrl) {
    const std::vector<Robot>& robots = world.robots();
    const auto drop_others = [&] {
        for (auto it = selected_.begin(); it != selected_.end();)
            it = robots[*it].player == world.human() ? std::next(it) : selected_.erase(it);
    };
    if (const std::optional<size_t> hit = robot_at(world, x, y)) {
        if (robots[*hit].player == world.human() && ctrl) {
            drop_others();
            if (!selected_.erase(*hit)) selected_.insert(*hit);
            sound("click");
            return;
        }
        if (!modern_.on && robots[*hit].player != world.human() && own_selected(world))
            return attack_selected(world, *hit);
        sound("click");
        selected_ = {*hit};
        return;
    }
    if (modern_.on) {
        if (!ctrl) selected_.clear();
        return;
    }
    if (!own_selected(world)) return;
    const std::optional<Tile> cell = ground_cell(x, y);
    if (cell && send(world, *cell)) sound(mark_red_ ? "set-enmy" : "go-there");
}

void Mission::attack_selected(World& world, size_t enemy) {
    const std::vector<Robot>& robots = world.robots();
    sound("set-enmy");
    for (auto it = selected_.begin(); it != selected_.end();)
        it = robots[*it].player == world.human() ? std::next(it) : selected_.erase(it);
    for (size_t i = robots.size(); i-- > 0;)
        if (selected_.count(i)) {
            marches_.erase(i);
            world.attack(i, enemy);
        }
    selected_.insert(enemy);
}

bool Mission::send(World& world, Tile cell) {
    if (!own_selected(world) || cell.x <= 0 || cell.y <= 0 || cell.x >= width_ - 1 || cell.y >= height_ - 1)
        return false;
    mark_ = cell;
    mark_frame_ = frames_;
    // Red on and beside the base of another player.
    mark_red_ = false;
    for (int i = 0; i < static_cast<int>(bases_.size()); ++i)
        if (i != world.human() && bases_[i].state != 0 &&
            std::abs(cell.x - static_cast<int>(bases_[i].x / kCell)) <= 1 &&
            std::abs(cell.y - static_cast<int>(bases_[i].y / kCell)) <= 1)
            mark_red_ = true;
    const std::vector<Robot>& robots = world.robots();
    for (size_t i = robots.size(); i-- > 0;)
        if (robots[i].player == world.human() && selected_.count(i)) {
            marches_.erase(i);
            world.move(i, cell);
        }
    return true;
}

// The own robots whose box the frame touches are selected; with Ctrl, in addition to those from before.
void Mission::drag(const World& world, int x, int y) {
    const int left = std::min(press_x_, x), right = std::max(press_x_, x);
    const int top = std::min(press_y_, y), bottom = std::max(press_y_, y);
    selected_.clear();
    const std::vector<Robot>& robots = world.robots();
    for (size_t i = 0; i < robots.size(); ++i) {
        const std::optional<Box> box = box_of(robots[i]);
        const bool hit = box && left < box->x2 && box->x1 < right && top < box->y2 && box->y1 < bottom;
        if (robots[i].player == world.human() && !robots[i].dead && (hit || (add_ && before_drag_.count(i))))
            selected_.insert(i);
    }
}

// Shift keeps the own selection as a group. Without it the group is selected and the camera flies to its middle.
void Mission::group(const World& world, size_t number, bool keep) {
    std::vector<size_t>& group = groups_.at(number);
    const std::vector<Robot>& robots = world.robots();
    if (keep) {
        group.clear();
        for (const size_t i : selected_)
            if (robots[i].player == world.human()) group.push_back(i);
        if (group.empty()) return;
        // "Gruppe %d gespeichert. Drücken Sie %d, um sie aufzurufen."
        std::string text = lang_text(lang_, 19);
        for (size_t at; (at = text.find("%d")) != std::string::npos;) text.replace(at, 2, std::to_string(number + 1));
        say(std::move(text));
        return;
    }
    group.erase(std::remove_if(group.begin(), group.end(), [&](size_t i) { return robots[i].dead; }), group.end());
    if (group.empty()) return;
    selected_ = {group.begin(), group.end()};
    // The mean of the cells, in whole cells.
    int x = 0, y = 0;
    for (const size_t i : group) {
        x += static_cast<int>(robots[i].x / kCell);
        y += static_cast<int>(robots[i].y / kCell);
    }
    const int count = static_cast<int>(group.size());
    from_ = to_ = camera_;
    const int column = x / count, row = y / count;
    to_.x = static_cast<float>(column) * kCell + kCell / 2;
    to_.y = static_cast<float>(row) * kCell + kCell / 2;
    flight_ = 0;
}

void Mission::input(const Event& event, const std::set<int>& held) {
    if (!world_) return;
    World& world = *world_;
    if (over()) return input_when_over(event);
    if (!world.storm_drain() && event.type == Event::Type::kKey && held.count(kShift) != 0) {
        const bool win = held.count('W') != 0 && held.count('N') != 0;
        if (win || (held.count('L') != 0 && held.count('S') != 0))
            return world.decide(win ? Outcome::kWon : Outcome::kLost);
    }
    if (modern_.on && modern_input(world, event, held)) return;
    if (building_) return shop_input(world, event);
    if (event.type == Event::Type::kKey) key_command(event.key, held);
    // Enter turns the camera to the nearest quarter, as after the shake of a blown base (rr_soft.exe 0x409d10).
    // ponytail: as the jumps of the camera in 15 pictures, the original takes 10.
    if (event.type == Event::Type::kKey && event.key == re::kVkReturn && !flying()) {
        from_ = to_ = camera_;
        to_.heading = static_cast<float>((static_cast<int>(camera_.heading) + 32) / 64 * 64 & 255);
        flight_ = 0;
        return;
    }
    // A tip goes with the next button that goes down.
    if (event.type == Event::Type::kClick || event.type == Event::Type::kRightClick) hint_ = 0;
    switch (event.type) {
        case Event::Type::kMove:
            move_pointer(world, event);
            break;
        case Event::Type::kClick:
            press(world, event, held);
            break;
        case Event::Type::kRelease:
            if (pressed_ && !dragging_) click(world, event.x, event.y, add_);
            pressed_ = dragging_ = false;
            break;
        case Event::Type::kRightClick:
            right_click(event);
            break;
        case Event::Type::kKey:
            if (event.key == kSpace) return open_shop();
            if (event.key >= '1' && event.key <= '6')
                group(world, static_cast<size_t>(event.key - '1'), held.count(kShift) != 0);
            break;
        case Event::Type::kBlur:
            pressed_ = dragging_ = false;
            break;
        case Event::Type::kKeyUp:
        case Event::Type::kChar:
        case Event::Type::kRightRelease:
        case Event::Type::kMiddleClick:
        case Event::Type::kMiddleRelease:
        case Event::Type::kWheel:
            break;
    }
}

void Mission::input_when_over(const Event& event) {
    if (event.type == Event::Type::kMove) pointer_x_ = event.x, pointer_y_ = event.y;
    // Esc leaves a mission that is over as Enter does (rr_soft.exe 0x4047d5).
    if (event.type == Event::Type::kKey && (event.key == re::kVkReturn || event.key == re::kVkEscape)) ended_ = true;
}

void Mission::move_pointer(const World& world, const Event& event) {
    // A frame that is pulled out of the window keeps its last place in the picture.
    if (pressed_ && event.x < 0) return;
    pointer_x_ = event.x;
    pointer_y_ = event.y;
    if (!pressed_) return;
    if (!dragging_ && (std::abs(event.x - press_x_) > kTolerance || std::abs(event.y - press_y_) > kTolerance)) {
        dragging_ = true;
        before_drag_ = selected_;
    }
    if (dragging_) drag(world, event.x, event.y);
}

void Mission::press(World& world, const Event& event, const std::set<int>& held) {
    pointer_x_ = press_x_ = event.x;
    pointer_y_ = press_y_ = event.y;
    // The map display comes first: a click on it sends the selected robots at once, without a sound.
    if (const auto at = on_minimap(event.x, event.y)) {
        send(world, {static_cast<int>((*at)[0] / kCell), static_cast<int>((*at)[1] / kCell)});
        return;
    }
    add_ = held.count(kControl) != 0;
    // A click on a robot acts when the button goes down (adjust.ini: weird_mouse_behavior), all else when it comes
    // up.
    if (robot_at(world, event.x, event.y))
        click(world, event.x, event.y, add_);
    else
        pressed_ = true;
}

void Mission::right_click(const Event& event) {
    // On the map display the camera jumps there.
    // ponytail: one jump a click; the original also follows while the right button is held.
    if (const auto at = on_minimap(event.x, event.y)) {
        camera_.x = (*at)[0], camera_.y = (*at)[1];
        flight_ = 1;
        return;
    }
    if (!selected_.empty()) sound("click");
    selected_.clear();
}

// The ring on the cell an order went to: growing and fading for a few frames.
void Mission::draw_mark(const View& view) {
    const int age = std::max(0, frames_ - mark_frame_ - 1);
    const int alpha = std::min(kMarkAlpha - age * kMarkFade, 255);
    if (!world_ || age >= kMarkFrames || alpha <= 0) return;
    const float x = (mark_.x + 0.5f) * kCell, y = (mark_.y + 0.5f) * kCell;
    const float size = (kMarkStart + age) * 2 * kMarkSize;
    const auto corner = [&](float dx, float dy) {
        const float cx = x + dx * size, cy = y + dy * size;
        return Scene::Point{cx,           cy,           height_at(cx, cy) + kMarkLift,
                            (dx + 1) / 2, (dy + 1) / 2, static_cast<uint32_t>(alpha) * 0x010101u};
    };
    Scene::Batch& batch = marks_[mark_red_ ? 1 : 0];
    batch.points = {corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, -1), corner(1, 1), corner(-1, 1)};
    draw_batch(batch, camera_, view, false, renderer_);
}

void Mission::fill(int texture, float x, float y, float scale, int x1, int y1, int x2, int y2) {
    renderer_.draw_quad(texture, x + x1 * scale, y + y1 * scale, (x2 - x1 + 1) * scale, (y2 - y1 + 1) * scale);
}

void Mission::corners(int texture, float x, float y, float scale, const Box& b, int length) {
    for (const int row : {b.y1, b.y2}) {
        fill(texture, x, y, scale, b.x1, row, b.x1 + length, row);
        fill(texture, x, y, scale, b.x2 - length, row, b.x2, row);
    }
    for (const int column : {b.x1, b.x2}) {
        fill(texture, x, y, scale, column, b.y1, column, b.y1 + length);
        fill(texture, x, y, scale, column, b.y2 - length, column, b.y2);
    }
}

void Mission::draw_selection(float x, float y, float scale) {
    // rr_soft.exe 0x43e7c0: over a mined robot the seconds it has left.
    // ponytail: the number only, not the two pulsing sprites of 0x439474, until someone misses them.
    if (world_)
        for (const Robot& robot : world_->robots()) {
            if (robot.dead || robot.mine <= 0) continue;
            const std::optional<Box> box = box_of(robot);
            if (!box) continue;
            const std::string left = std::to_string((robot.mine + 15) / 30);
            write(red_, x, y, scale, (box->x1 + box->x2 - red_.font->width(left)) / 2, box->y1, left);
        }
    if (!world_) return;
    // Columns x1 to x2 and rows y1 to y2 of the 640x480 picture.
    const auto rect = [&](int texture, int x1, int y1, int x2, int y2) { fill(texture, x, y, scale, x1, y1, x2, y2); };
    const auto outline = [&](int texture, int x1, int y1, int x2, int y2) {
        rect(texture, x1, y1, x2, y1);
        rect(texture, x1, y2, x2, y2);
        rect(texture, x1, y1, x1, y2);
        rect(texture, x2, y1, x2, y2);
    };
    const auto brackets = [&](int texture, Box b, int length) { corners(texture, x, y, scale, b, length); };
    const std::vector<Robot>& robots = world_->robots();
    for (size_t i = 0; i < robots.size(); ++i) {
        const bool chosen = selected_.count(i) != 0;
        if (robots[i].dead || (!chosen && robots[i].player != world_->human())) continue;
        const std::optional<Box> b = box_of(robots[i]);
        if (!b) continue;
        const std::array<int, 2>& colour = colours_.at(robots[i].player);
        const int length = std::max(4, (b->x2 - b->x1) / 8);
        brackets(colour[0], *b, length);
        if (!chosen) continue;
        // In a black frame the life bar, as long as the hit points left, below it in yellow what is left of the time to
        // reload, and a second pair of brackets.
        const int width = b->x2 - b->x1, life = width * std::max(0, robots[i].hp) / robots[i].max_hp;
        if (life > 0) rect(colour[1], b->x1 + 1, b->y1 - 5, b->x1 + life, b->y1 - 4);
        outline(black_, b->x1, b->y1 - 6, b->x2, b->y1 - 3);
        const int full = world_->reload_time(robots[i].weapon, robots[i].booster);
        const int wait = full > 0 ? width * robots[i].reload / full : 0;
        if (wait > 0) rect(yellow_bar_, b->x1, b->y1 - 2, b->x1 + wait - 1, b->y1 - 1);
        brackets(colour[1], {b->x1 + 1, b->y1 + 1, b->x2 - 1, b->y2 - 1}, length - 1);
    }
    if (dragging_)
        outline(white_, std::min(press_x_, pointer_x_), std::min(press_y_, pointer_y_), std::max(press_x_, pointer_x_),
                std::max(press_y_, pointer_y_));
}

// At the pointer, inside the picture, once it has rested long enough on a robot.
void Mission::draw_tooltip(float x, float y, float scale) {
    if (!world_ || !hover_ || frames_ - hover_since_ <= kTooltipFrames) return;
    const Robot& robot = world_->robots()[*hover_];
    std::string text = lang_text(lang_, 100 + robot.weapon) + " + " + lang_text(lang_, 200 + robot.legs);
    if (robot.booster >= 0) text += " + " + lang_text(lang_, 732 + robot.booster);  // 0x4747f0
    write(yellow_, x, y, scale, std::min(pointer_x_, picture_width_ - yellow_.font->width(text)), pointer_y_, text);
}

// The pointers of the original: mouse1 plain, mouse2 with a selection, mouse4 and mouse3 the same over an enemy.
void Mission::draw_pointer(float x, float y, float scale) {
    if (!world_ || pointer_x_ < 0 || pointer_y_ < 0) return;
    const std::optional<size_t> over = robot_at(*world_, pointer_x_, pointer_y_);
    const bool enemy = over && world_->robots()[*over].player != world_->human();
    // An armed attack-move shows the pointer of an attack.
    const int which = arming_ ? 2 : own_selected(*world_) ? (enemy ? 2 : 1) : (enemy ? 3 : 0);
    // Its tip is two pixels in from the corner of the 32x32 picture.
    renderer_.draw_quad(pointers_[which], x + ((pointer_x_ & ~1) - 2) * scale, y + (pointer_y_ - 2) * scale, 32 * scale,
                        32 * scale);
}

}  // namespace rr
