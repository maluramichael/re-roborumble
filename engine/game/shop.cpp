// The build screen and what the mission view shows of the production: funds, the robot being built, the ones ready,
// and the energy of the bases.
// Places, angles and timing are those of rr_soft.exe, checked on pictures of the original (docs/exploration.md,
// "Baubildschirm").
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "assets/picture.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/mission.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
constexpr int kHuman = 0;
constexpr int kEnter = 0x0D, kEscape = 0x1B, kSpace = 0x20;

// Where a part or the robot shows: a rectangle of the 640x480 picture, the model in the axes of the original (z down)
// and the eye looking at it.
struct Slot {
    int x1, y1, x2, y2;
    float x, y, z;
    float distance, pitch;
};
// The outer column of the left side from the top, then the inner one. By the number of the weapon.
constexpr Slot kWeapons[] = {
    {33, 23, 111, 105, 30, 0, 30, -457, -37},    {46, 118, 120, 189, 24, 0, 26, -346, -33},
    {57, 210, 131, 280, 16, 0, 38, -347, -28},   {67, 296, 141, 372, -23, -20, 0, -383, -34},
    {114, 32, 192, 95, 0, 64, 0, -434, -36},     {123, 118, 203, 188, 0, 0, 0, -363, -28},
    {132, 210, 211, 282, 0, 35, -30, -523, -27}, {146, 293, 222, 365, 0, 0, 0, -346, -32},
};
// The inner column of the right side, then the outer one.
constexpr Slot kLegs[] = {
    {462, 24, 543, 100, 0, 0, 72, -244, -49},  {450, 116, 532, 186, 0, 0, 39, -276, -32},
    {441, 212, 521, 282, 0, 44, 0, -316, -22}, {433, 293, 511, 365, 0, 30, 0, -344, -39},
    {546, 30, 617, 98, 0, 0, -5, -373, -32},   {532, 117, 605, 185, 0, 0, 0, -274, -38},
    {524, 213, 599, 280, 0, 0, 0, -443, -36},  {514, 300, 581, 362, 0, 0, 39, -317, -33},
};
// The robot in the middle, a click on it orders. It stands where its legs do in their own slot, z further down.
constexpr Slot kMiddle{251, 31, 395, 207, 0, 0, 67, -438, -36};
// The robot being built, in the lower left corner of the mission view.
constexpr Slot kPending{10, 390, 70, 450, 0, 0, 40, -280, -54};
constexpr float kPendingView = 246, kPendingHeading = 192;
// The red brackets about a chosen part.
constexpr Box kWeaponMarks[] = {{58, 42, 97, 83}, {69, 129, 108, 172}};
constexpr Box kLegsMarks[] = {{483, 43, 525, 85}, {470, 127, 511, 169}};

// The light the parts have before that from the side. The original leaves whatever the mission drew last; this grey
// matches its pictures.
constexpr uint32_t kShopLight = 0x646464;
constexpr int kNoticeFrames = 31;
constexpr int kBlinkFrames = 30;
constexpr int kLineStep = 8;                        // pixels a frame the red line of an order climbs
constexpr int kMessages = 5;                        // lines on the view
constexpr int kMessageStay = 300, kMessageGo = 60;  // frames: the first one goes after 5 s, the next every second
constexpr int kProgress = 50;                       // pixels the line of the production goes down

// What the description of a part calls its firepower and its speed: tables of rr_soft.exe (0x52c1d8, 0x52c218) by
// the number of the part. A firepower below 0 is the text 744 - n of lang.ini.
constexpr int kFirepower[] = {100, 110, 140, -1, -2, 120, -5, 999, 100, 150, 150, 120, 50, -3, 100, -4};
constexpr int kSpeed[] = {100, 110, 110, 60, 140, 90, 70, 50, 100, 90, 80, 60, 150, 70, 60, 50};

// Where the energy bar stands: base_status_* of adjust.ini.
constexpr int kBarLeft = 400, kBarRight = 619, kBarTop = 460, kBarHeight = 8, kBarStep = 20;
constexpr int kBarThird = 73;  // one level of energy

bool inside(const Slot& slot, int x, int y) {
    return x >= slot.x1 && x <= slot.x2 && y >= slot.y1 && y <= slot.y2;
}

// The window of the slot, for the renderer. The focal length across is its width, the one downwards 5/4 of its height.
View view_of(const Slot& slot, float x, float y, float scale) {
    const int width = slot.x2 - slot.x1, height = slot.y2 - slot.y1;
    return {width, height, x + slot.x1 * scale, y + slot.y1 * scale, scale, 1.25f * height / width};
}

}  // namespace

void Mission::load_shop(const PakSet& paks) {
    const std::vector<uint8_t> lang = paks.read("lang.ini");
    lang_ = "\n" + std::string(lang.begin(), lang.end());
    const auto letters = [&](const std::string& name) {
        return Letters{std::make_unique<Font>(paks.read(name + ".pcx"), paks.read(name + ".fnt")), {}};
    };
    yellow_ = letters("eusml1");
    red_ = letters("eusml3");
    small_ = letters("plain");
    small_.solid = true;
    big_ = letters("bigfont");
    name_ = letters("eusml2");
    hint_ = 600;  // "Robos bauen mit Space-Taste", from the start of the mission

    const std::map<std::string, std::string> adjust = ini_values(paks.read("adjust.ini"));
    const auto setting = [&](const char* key) {
        const auto found = adjust.find(key);
        return found == adjust.end() ? std::string() : found->second;
    };
    const auto colour = [&](const char* key) {
        unsigned r = 255, g = 255, b = 255;
        std::sscanf(setting(key).c_str(), "%u,%u,%u", &r, &g, &b);
        return rgb565(r << 16 | g << 8 | b);
    };
    category_colour_ = colour("shop_categories_color");
    value_colour_ = colour("shop_values_color");
    popup_frames_ = std::atoi(setting("hint_initial_popup_time").c_str());

    const std::vector<uint8_t> reflux = paks.read("reflux.ini");
    // The tables end one part short of kParts; the last one is on no build screen of a campaign.
    for (int i = 0; i < static_cast<int>(std::size(kFirepower)); ++i) {
        const auto head = ini_values(reflux, "Head" + std::to_string(i));
        const auto legs = ini_values(reflux, "Legs" + std::to_string(i));
        const auto number = [](const std::map<std::string, std::string>& values, const char* key) {
            const auto found = values.find(key);
            return found == values.end() ? 0 : std::atoi(found->second.c_str());
        };
        const auto row = [&](int label, int value) {
            return std::pair{lang_text(lang_, label), std::to_string(value)};
        };
        const int power = kFirepower[i];
        descriptions_[i] = {lang_text(lang_, 700 + i),
                            {{lang_text(lang_, 750), power < 0 ? lang_text(lang_, 744 - power) : std::to_string(power)},
                             row(751, static_cast<int>(std::lround(number(head, "ReloadTime") / 15.0))),
                             row(752, number(head, "ShootRange") / 200),
                             row(753, number(head, "MetalCost"))}};
        descriptions_[kParts + i] = {
            lang_text(lang_, 716 + i),
            {row(754, kSpeed[i]), row(755, number(legs, "InitialEnergy")), row(756, number(legs, "MetalCost"))}};
    }

    // Pure green marks the holes the models show through.
    Image picture = decode_tga(paks.read("effect/shop.tga"));
    make_transparent(picture, 0x00FF00);
    shop_picture_ = renderer_.add_texture(picture);
    Image pointer = decode_pcx(paks.read("effect/mouse.pcx"));
    make_transparent(pointer, 0);
    shop_pointer_ = renderer_.add_texture(pointer);
    const auto plain = [&](uint32_t colour) { return renderer_.add_texture({1, 1, {0xFF000000u | colour}}); };
    line_red_ = plain(0xFF0000);
    box_red_ = plain(0xBD1000);
    box_line_ = plain(0x9C6500);
    underline_ = plain(colour("shop_underline_color"));
    grey_ = plain(rgb565(0x808080));
    Image scale = decode_tga(paks.read("effect/pasek.tga"));
    for (uint32_t& pixel : scale.pixels) pixel = rgb565(pixel);
    energy_scale_ = renderer_.add_texture(scale);

    // The first part of each kind is chosen.
    if (!world_) return;
    const World& world = *world_;
    for (int i = kParts - 1; i >= 0; --i) {
        if (world.offers_weapon(i)) chosen_weapon_ = i;
        if (world.offers_legs(i)) chosen_legs_ = i;
    }
}

// Only while the own base stands.
void Mission::open_shop() {
    if (bases_[kHuman].state == 0) return;
    building_ = true;
    pressed_ = dragging_ = false;
    part_ = -1;
    ++openings_;
    // The tip lines of the first two visits.
    hint_ = openings_ == 1 ? 602 : openings_ == 2 ? 605 : 0;
    sounds_.push_back("wav/shop-on.wav");
}

void Mission::shop_input(World& world, const Event& event) {
    const auto close = [&] {
        building_ = false;
        hint_ = openings_ == 1 ? 604 : 0;  // after the first visit: the tip about the map display
        sounds_.push_back("wav/shop-off.wav");
    };
    switch (event.type) {
        case Event::Type::kMove:
            pointer_x_ = event.x;
            pointer_y_ = event.y;
            break;
        case Event::Type::kClick:
            pointer_x_ = event.x;
            pointer_y_ = event.y;
            // ponytail: slot n holds part n, which is Red Star's side; Terraflux's parts are 8 to 15.
            // Mission 3: after the first order the choice stays (world.h).
            for (int i = 0; i < 8 && world.fixed_choice().first < 0; ++i) {
                if (inside(kWeapons[i], event.x, event.y) && world.offers_weapon(i)) {
                    chosen_weapon_ = i;
                    sounds_.push_back("wav/shop-on.wav");
                }
                if (inside(kLegs[i], event.x, event.y) && world.offers_legs(i)) {
                    chosen_legs_ = i;
                    sounds_.push_back("wav/shop-on.wav");
                }
            }
            if (inside(kMiddle, event.x, event.y)) order(world);
            break;
        case Event::Type::kRightClick:
            close();
            break;
        case Event::Type::kKey:
            if (event.key == kEnter) order(world);
            if (event.key == kSpace || event.key == kEscape) close();
            break;
        case Event::Type::kRelease:
        case Event::Type::kKeyUp:
        case Event::Type::kBlur:
            break;
    }
}

void Mission::order(World& world) {
    const bool paid = world.order(kHuman, chosen_weapon_, chosen_legs_);
    notice_ = lang_text(lang_, paid ? 560 : 561);
    ordered_at_ = frames_;
    hint_ = 0;
    if (!paid) return;
    line_at_ = frames_;
    sounds_.push_back("wav/release.wav");
}

void Mission::say(std::string text) {
    messages_.push_back(std::move(text));
    if (messages_.size() > kMessages) messages_.pop_front();
    message_frames_ = kMessageStay;
    sounds_.push_back("wav/window.wav");
}

void Mission::advance_hud(const World& world, size_t robots_before) {
    for (size_t i = robots_before; i < world.robots().size(); ++i) {
        const Robot& robot = world.robots()[i];
        if (robot.player != kHuman) continue;
        // Both two-legged chassis have the same name, a letter tells them apart.
        const std::string letter = robot.legs == 0 ? " A" : robot.legs == 8 ? " B" : "";
        say(lang_text(lang_, 562) + ": " + lang_text(lang_, 700 + robot.weapon) + " + " +
            lang_text(lang_, 716 + robot.legs) + letter + ".");
        sounds_.push_back("wav/scanner.wav");
    }
    if (!messages_.empty() && --message_frames_ <= 0) {
        messages_.pop_front();
        message_frames_ = kMessageGo;
    }

    const std::deque<Order>& queue = world.orders(kHuman);
    int done = 0;
    if (!queue.empty()) {
        const int total = world.rules().ticks(world.rules().cost(queue.front().weapon, queue.front().legs));
        done = (total - queue.front().ticks_left) * kProgress / std::max(1, total);
    }
    if (done > progress_) sounds_.push_back("wav/teksty.wav");
    progress_ = done;
}

const std::array<int, 5>& Mission::glyph(Letters& letters, uint8_t c) {
    std::optional<std::array<int, 5>>& known = letters.glyphs[c];
    if (!known) {
        int top = 0, advance = 0;
        Image image = letters.font->glyph(static_cast<char>(c), top, advance);
        if (letters.solid)
            for (uint32_t& pixel : image.pixels)
                if (pixel >> 24) pixel = 0xFFFFFFFFu;
        known = {image.pixels.empty() ? -1 : renderer_.add_texture(image), image.width, image.height, top, advance};
    }
    return *known;
}

int Mission::write(Letters& letters, float x, float y, float scale, int tx, int ty, const std::string& text,
                   uint32_t light, bool shadow) {
    int width = 0;
    for (const char c : text) {
        const std::array<int, 5>& known = glyph(letters, static_cast<uint8_t>(c));
        const int texture = known[0], w = known[1], h = known[2], top = known[3], advance = known[4];
        const auto put_at = [&](int dx, uint32_t tint) {
            const float left = x + (tx + width + dx) * scale, up = y + (ty + top + dx) * scale;
            const float right = left + w * scale, down = up + h * scale;
            const Vertex a{left, up, 0, 0, 0, tint}, b{right, up, 1, 0, 0, tint}, d{left, down, 0, 1, 0, tint},
                e{right, down, 1, 1, 0, tint};
            const Vertex quad[] = {a, b, e, a, e, d};
            renderer_.draw(texture, quad, 6);
        };
        if (texture >= 0) {
            if (shadow) put_at(1, 0);
            put_at(0, light);
        }
        width += advance;
    }
    return width;
}

void Mission::draw_shop(float x, float y, float scale) {
    renderer_.draw_quad(black_, x, y, 640 * scale, 480 * scale);
    if (!world_) return;
    const World& world = *world_;

    // One counter turns and animates everything: a step of the heading and a frame of the loop each picture.
    const float turn = (spin_ & 255) * kTurn;
    const auto animation = [&](const Part& part) {
        return part.loop_begin + spin_ % std::max(1, part.loop_end - part.loop_begin + 1);
    };
    const auto camera_of = [](const Slot& slot) { return Camera{0, slot.pitch, 0, 0, slot.distance}; };
    const auto middle = [&] {
        const Camera camera = camera_of(kMiddle);
        const Slot& stand = kLegs[chosen_legs_ % 8];
        const float down = stand.z + kMiddle.z;
        Part& legs = legs_.at(chosen_legs_);
        Part& weapon = weapons_.at(chosen_weapon_);
        const View view = view_of(kMiddle, x, y, scale);
        const int frame = animation(legs);
        const float top = legs.model.top[frame % legs.model.top.size()] + weapon.pivot_z + legs.pivot_z;
        renderer_.clear_depth();
        put(legs.model, frame, stand.x, stand.y, -down, turn, kShopLight, false, camera, view, true);
        put(weapon.model, animation(weapon), stand.x, stand.y, top - down, turn, kShopLight, false, camera, view, true);
    };
    const auto part = [&](Part& shown, const Slot& slot) {
        renderer_.clear_depth();
        put(shown.model, animation(shown), slot.x, slot.y, -slot.z, turn, kShopLight, false, camera_of(slot),
            view_of(slot, x, y, scale), true);
    };
    for (int i = 0; i < 8; ++i) {
        if (world.offers_weapon(i)) part(weapons_.at(i), kWeapons[i]);
        if (world.offers_legs(i)) part(legs_.at(i), kLegs[i]);
    }
    middle();

    renderer_.clear_depth();
    renderer_.draw_quad(shop_picture_, x, y, 640 * scale, 480 * scale);

    // Two brackets, one a pixel about the other (adjust.ini: double_sel_frame).
    // ponytail: brackets only for the first two slots, the ones A1 fills; the others are in the .exe.
    const auto mark = [&](const Box& box) {
        corners(line_red_, x, y, scale, box, 5);
        corners(line_red_, x, y, scale, {box.x1 - 1, box.y1 - 1, box.x2 + 1, box.y2 + 1}, 5);
    };
    if (chosen_weapon_ < 2) mark(kWeaponMarks[chosen_weapon_]);
    if (chosen_legs_ < 2) mark(kLegsMarks[chosen_legs_]);
    const int line = kMiddle.y2 - (frames_ - line_at_) * kLineStep;
    if (line >= kMiddle.y1) fill(line_red_, x, y, scale, kMiddle.x1, line, kMiddle.x2, line);

    // Written letter by letter, one more each picture, where the whole text will stand.
    const int age = frames_ - ordered_at_;
    if (age < kNoticeFrames)
        write(yellow_, x, y, scale, 330 - yellow_.font->width(notice_) / 2, 310,
              notice_.substr(0, static_cast<size_t>(age) + 1));

    const auto value = [&](int number, int baseline, int amount) {
        write(yellow_, x, y, scale, 250, baseline, lang_text(lang_, number));
        const std::string text = std::to_string(amount);
        write(yellow_, x, y, scale, 400 - yellow_.font->width(text), baseline, text);
    };
    value(503, 364, world.rules().cost(chosen_weapon_, chosen_legs_));
    value(504, 381, world.funds(kHuman));

    if (hint_ != 0) draw_tip(x, y, scale, hint_);
    draw_description(x, y, scale);
    if (pointer_x_ >= 0 && pointer_y_ >= 0)
        renderer_.draw_quad(shop_pointer_, x + ((pointer_x_ & ~1) - 2) * scale, y + (pointer_y_ - 2) * scale,
                            32 * scale, 32 * scale);
}

int Mission::part_under(int x, int y) const {
    for (int i = 0; world_ && i < 8; ++i) {
        if (inside(kWeapons[i], x, y) && world_->offers_weapon(i)) return i;
        if (inside(kLegs[i], x, y) && world_->offers_legs(i)) return kParts + i;
    }
    return -1;
}

std::vector<std::string> Mission::description() const {
    if (!building_ || part_ < 0 || frames_ - part_since_ < popup_frames_) return {};
    const Description& part = descriptions_[part_];
    std::vector<std::string> lines{part.name};
    for (const auto& [label, value] : part.rows) lines.push_back(label + " " + value);
    return lines;
}

// Plain text beside the pointer, without a box, where rr_soft.exe puts it (0x41cc00): the name with a line under it,
// below it the labels and right of them the values, the whole kept on the picture.
void Mission::draw_description(float x, float y, float scale) {
    if (description().empty()) return;
    const Description& part = descriptions_[part_];
    int labels = 0, values = 0;
    for (const auto& [label, value] : part.rows) {
        labels = std::max(labels, small_.font->width(label));
        values = std::max(values, small_.font->width(value));
    }
    const int step = glyph(small_, 'W')[2] + 4;
    int left = pointer_x_, top = pointer_y_ - 15;
    int column = (pointer_x_ + 20) & ~1, row = pointer_y_ + 10;
    int right = (column + 10 + labels + values) & ~1;
    int end = pointer_x_ + yellow_.font->width(part.name) + 2;
    const int below = row + step * static_cast<int>(part.rows.size()) - 440;
    if (below > 0) row -= below, top -= below;
    if (const int beyond = right - 620; beyond > 0) right -= beyond, column -= beyond, left -= beyond, end -= beyond;
    end = (std::max(end, right) + 2) & ~1;
    left = std::max(left, 0) & ~1;
    top = std::max(top, 0);
    if (end >= 640) left = (left - (end - 639)) & ~1, end = 638;

    fill(underline_, x, y, scale, left, top + 20, end - 1, top + 21);  // both even: the original drops a column
    write(name_, x, y, scale, left + 2, top + 17, part.name, 0, false);
    write(name_, x, y, scale, left, top + 15, part.name, 0xFFFFFF, false);
    for (size_t i = 0; i < part.rows.size(); ++i) {
        const auto& [label, value] = part.rows[i];
        const int baseline = row + 10 + step * static_cast<int>(i);
        write(small_, x, y, scale, column, baseline, label, category_colour_);
        write(small_, x, y, scale, right - 4 - small_.font->width(value), baseline, value, value_colour_);
    }
}

// One bar per main base, the first one on top: the thirds are its three levels of energy, the mark stands at the
// left end while it has all of it and goes right by a third a stage and by the part of the stage lost (rr_soft.exe
// 0x475600).
void Mission::draw_energy(float x, float y, float scale) {
    const auto rect = [&](int texture, int x1, int y1, int x2, int y2) { fill(texture, x, y, scale, x1, y1, x2, y2); };
    // Grey on top and left, black right and below.
    const auto bevel = [&](int x1, int y1, int x2, int y2) {
        rect(grey_, x1, y1, x2, y1);
        rect(grey_, x1, y1, x1, y2);
        rect(black_, x2, y1, x2, y2);
        rect(black_, x1, y2, x2, y2);
    };
    int top = kBarTop;
    for (const Base& base : bases_)
        if (base.state != 0) top -= kBarStep;
    for (int i = 0; i < kBases; ++i) {
        if (bases_[i].state == 0) continue;
        bevel(kBarLeft - 1, top, kBarRight + 1, top + kBarHeight);
        renderer_.draw_quad(energy_scale_, x + kBarLeft * scale, y + (top + 1) * scale, 3 * kBarThird * scale,
                            (kBarHeight - 1) * scale);
        for (int third = 0; third <= 3; ++third) {
            const int at = kBarLeft + third * kBarThird;
            bevel(at, top, at + 1, top + kBarHeight);
        }
        int mark = kBarLeft;
        if (world_) {
            const MainBase& own = world_->base(i);
            mark +=
                (3 - own.stages) * kBarThird + (world_->full_energy() - own.energy) * kBarThird / world_->full_energy();
        }
        rect(colours_[i][1], mark - 1, top - 4, mark + 1, top + kBarHeight + 4);
        bevel(mark - 2, top - 4, mark + 2, top + kBarHeight + 4);
        top += kBarStep;
    }
}

void Mission::draw_tip(float x, float y, float scale, int number) {
    if (frames_ / kBlinkFrames % 2 == 0) write(red_, x, y, scale, 10, 470, lang_text(lang_, 599));
    write(yellow_, x, y, scale, 60, 470, lang_text(lang_, number));
}

// "Mission erfüllt" or "fehlgeschlagen" over the view, until Enter.
void Mission::draw_end(float x, float y, float scale) {
    if (!world_ || world_->outcome() == Outcome::kRunning) return;
    const std::string text = lang_text(lang_, world_->outcome() == Outcome::kWon ? 501 : 500);
    write(big_, x, y, scale, 320 - big_.font->width(text) / 2, 201, text);
    draw_tip(x, y, scale, 606);
}

void Mission::draw_hud(float x, float y, float scale) {
    if (!world_) return;
    draw_energy(x, y, scale);
    if (bases_[kHuman].state != 0)
        write(yellow_, x, y, scale, 530, 20, lang_text(lang_, 504) + ": " + std::to_string(world_->funds(kHuman)));
    for (size_t i = 0; i < messages_.size(); ++i)
        write(red_, x, y, scale, 10, 20 + 20 * static_cast<int>(i), messages_[i]);
    if (hint_ != 0 && !over()) draw_tip(x, y, scale, hint_);

    const std::deque<Order>& queue = world_->orders(kHuman);
    if (queue.empty()) return;
    fill(box_red_, x, y, scale, 6, 386, 73, 454);
    for (const int column : {10, 70}) fill(box_line_, x, y, scale, column, 390, column, 450);
    for (const int row : {390, 450, 395 + progress_}) fill(box_line_, x, y, scale, 10, row, 70, row);

    Part& legs = legs_.at(queue.front().legs);
    Part& weapon = weapons_.at(queue.front().weapon);
    const View view = view_of(kPending, x, y, scale);
    const Camera camera{kPendingView, kPending.pitch, 0, 0, kPending.distance};
    const float turn = kPendingHeading * kTurn;
    renderer_.clear_depth();
    put(legs.model, 0, 0, 0, -kPending.z, turn, kShopLight, false, camera, view, true);
    put(weapon.model, 0, 0, 0, legs.model.top[0] + weapon.pivot_z + legs.pivot_z - kPending.z, turn, kShopLight, false,
        camera, view, true);
    write(small_, x, y, scale, 80, 447, std::to_string(queue.size()), 0xFFFF00, false);
}

}  // namespace rr
