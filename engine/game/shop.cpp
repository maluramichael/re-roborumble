// The build screen and what the mission view shows of the production: funds, the robot being built, the ones ready,
// and the energy of the bases.
// Places, angles and timing are those of rr_soft.exe, checked on pictures of the original (docs/exploration.md,
// "Baubildschirm").
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

#include "assets/picture.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/mission.h"
#include "game/parts.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
constexpr int kEnter = 0x0D, kEscape = 0x1B, kSpace = 0x20;

// Where a part or the robot shows: a rectangle of the 640x480 picture, the model in the axes of the original (z down)
// and the eye looking at it.
struct Slot {
    int x1, y1, x2, y2;
    float x, y, z;
    float distance, pitch;
    float heading = 0;  // of the eye, 256 to a turn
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
constexpr int kSlots = static_cast<int>(std::size(kWeapons));  // of the weapons, as many of the legs
// The nine boosters along the lower edge, by their number (0x52bb50). The defense booster shares the place of the
// attack booster; with both owned it moves to that of the camouflage, which can then not be bought (0x41aec0).
constexpr Slot kBoosterSlots[] = {
    {7, 431, 76, 478, 0, 0, 74, -279, -53, 43},     {88, 417, 154, 458, -64, -54, 80, -333, -183, 40},
    {169, 406, 238, 448, 0, 0, 63, -270, -52, 64},  {252, 399, 320, 443, 5, -2, 69, -172, -47, 442},
    {334, 397, 402, 442, 6, 0, 53, -290, -81, -57}, {418, 400, 486, 449, 0, 0, 66, -170, -62, -65},
    {491, 415, 557, 458, 0, 0, 65, -218, -56, 48},  {572, 433, 627, 475, 0, 0, 60, -279, -37, -73},
};
// The robot in the middle, a click on it orders. It stands where its legs do in their own slot, z further down.
constexpr Slot kMiddle{251, 31, 395, 207, 0, 0, 67, -438, -36};
// The robot being built, in the lower left corner of the mission view.
constexpr Slot kPending{10, 390, 70, 450, 0, 0, 40, -280, -54};
constexpr float kPendingView = 246, kPendingHeading = 192;
// The brackets about a chosen part (0x52bd8c, 0x52beec) and a chosen booster (0x52c04c).
constexpr Box kWeaponMarks[] = {{58, 42, 97, 83},   {69, 129, 108, 172},  {79, 224, 115, 268},  {84, 312, 120, 349},
                                {132, 49, 171, 86}, {141, 131, 181, 171}, {150, 225, 191, 264}, {159, 309, 200, 347}};
constexpr Box kLegsMarks[] = {{483, 43, 525, 85}, {470, 127, 511, 169}, {459, 224, 505, 264}, {450, 312, 493, 350},
                              {561, 43, 598, 81}, {545, 131, 585, 168}, {536, 224, 575, 263}, {528, 310, 564, 349}};
constexpr Box kBoosterMarks[] = {{25, 441, 51, 468},   {110, 424, 138, 451}, {193, 414, 218, 437},
                                 {269, 406, 301, 434}, {353, 410, 381, 429}, {438, 416, 465, 437},
                                 {510, 427, 539, 446}, {587, 443, 610, 463}};
// The models of the shop in effect/, by the number of the booster.
constexpr const char* kBoosterModels[] = {"speed",    "turnspd", "firepwr",  "range",   "b-ffreq",
                                          "b-shield", "b-cloak", "b-maxwep", "b-maxdef"};

// The light the parts have before that from the side. The original leaves whatever the mission drew last; this grey
// matches its pictures.
constexpr uint32_t kShopLight = 0x646464;
constexpr int kCubeStands = 29;  // the picture of the unfolding cube below its weapon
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
constexpr int kScannerVolume = -500;  // adjust.ini: scanner_volume, of each part of the line
constexpr int kBarThird = 73;         // one level of energy

bool inside(const Slot& slot, int x, int y) {
    return x >= slot.x1 && x <= slot.x2 && y >= slot.y1 && y <= slot.y2;
}

// The window of the slot, for the renderer. The focal length across is its width, the one downwards 5/4 of its height.
View view_of(const Slot& slot, float x, float y, float scale) {
    const int width = slot.x2 - slot.x1, height = slot.y2 - slot.y1;
    return {width, height, x + slot.x1 * scale, y + slot.y1 * scale, scale, 1.25f * height / width};
}

// Where the legs in the middle stand. The original takes the row of its table by the number of the part, not of the
// slot (rr_soft.exe 0x41c287): those of Terraflux, 8 to 15, are beyond the eight of the legs in the boosters' table,
// which follows it.
const Slot& stand_of(int legs) {
    return legs < kSlots ? kLegs[legs] : kBoosterSlots[legs - kSlots];
}

// The place of a booster among the slots and brackets.
int place_of(int booster, unsigned owned) {
    constexpr unsigned kBothMax = 1u << kAttackBooster | 1u << kDefenseBooster;
    if (booster != kDefenseBooster) return booster;
    return (owned & kBothMax) == kBothMax ? kCloakBooster : kAttackBooster;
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
    warning_pause_ = whole_number(setting("bua_timeout"), "adjust.ini: bua_timeout");
    alarm_delay_ = whole_number(setting("alarm_sound_delay"), "adjust.ini: alarm_sound_delay");
    category_colour_ = colour("shop_categories_color");
    value_colour_ = colour("shop_values_color");
    popup_frames_ = whole_number(setting("hint_initial_popup_time"), "adjust.ini: hint_initial_popup_time");

    const std::vector<uint8_t> reflux = paks.read("reflux.ini");
    // The tables end one part short of kParts; the last one is on no build screen of a campaign.
    for (int i = 0; i < static_cast<int>(std::size(kFirepower)); ++i) {
        const auto head = ini_values(reflux, "Head" + std::to_string(i));
        const auto legs = ini_values(reflux, "Legs" + std::to_string(i));
        const auto number = [](const std::map<std::string, std::string>& values, const char* key) {
            const auto found = values.find(key);
            return found == values.end() ? 0 : whole_number(found->second, std::string("reflux.ini: ") + key);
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

    const float booster_scale = real_number(setting("shop_booster_load_scale"), "adjust.ini: shop_booster_load_scale");
    for (int i = 0; world_ && i < kBoosters; ++i) {
        std::string line = lang_text(lang_, 760 + i);
        if (const size_t at = line.find("%d"); at != std::string::npos)
            line.replace(at, 2, std::to_string(world_->cost(0, 0, i) - world_->rules().cost(0, 0)));
        for (size_t at = line.find("%%"); at != std::string::npos; at = line.find("%%", at + 1)) line.erase(at, 1);
        Description& about = descriptions_[2 * kParts + i];
        about = {lang_text(lang_, 732 + i), {}};
        for (size_t from = 0, at = 0; at != std::string::npos; from = at + 1) {
            at = line.find('@', from);
            about.rows.push_back({line.substr(from, at - from), ""});
        }
        if ((owned_ >> i & 1) == 0) continue;
        const std::string name = std::string("effect/") + kBoosterModels[i];
        booster_models_[i] = load_animated(paks, name, name + ".msa", booster_scale, 15);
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
    if (!world_ || bases_[world_->human()].state == 0) return;
    building_ = true;
    pressed_ = dragging_ = arming_ = false;
    part_ = -1;
    ++openings_;
    // The tip lines of the first two visits.
    hint_ = openings_ == 1 ? 602 : openings_ == 2 ? 605 : 0;
    sound("shop-on");
}

void Mission::shop_input(World& world, const Event& event) {
    const auto close = [&] {
        building_ = false;
        hint_ = openings_ == 1 ? 604 : 0;  // after the first visit: the tip about the map display
        sound("shop-off");
    };
    switch (event.type) {
        case Event::Type::kMove:
            pointer_x_ = event.x;
            pointer_y_ = event.y;
            break;
        case Event::Type::kClick: {
            pointer_x_ = event.x;
            pointer_y_ = event.y;
            const int bx = event.x - inset_x(), by = event.y - inset_y();  // on the build screen
            // Mission 3: after the first order the choice stays (world.h).
            const int part = part_under(bx, by);
            if (part >= 2 * kParts) {  // a second click puts the booster back
                const int booster = part - 2 * kParts;
                chosen_booster_ = chosen_booster_ == booster ? -1 : booster;
                sound("shop-on");
            } else if (part >= 0 && world.fixed_choice().first < 0) {
                (part < kParts ? chosen_weapon_ : chosen_legs_) = part % kParts;
                sound("shop-on");
            }
            if (inside(kMiddle, bx, by)) order(world);
            break;
        }
        case Event::Type::kRightClick:
            close();
            break;
        case Event::Type::kKey:
            if (event.key == kEnter) order(world);
            if (event.key == kSpace || event.key == kEscape) close();
            break;
        case Event::Type::kRelease:
        case Event::Type::kRightRelease:
        case Event::Type::kMiddleClick:
        case Event::Type::kMiddleRelease:
        case Event::Type::kWheel:
        case Event::Type::kKeyUp:
        case Event::Type::kBlur:
        case Event::Type::kChar:
            break;
    }
}

void Mission::order(World& world) {
    const bool paid = world.order(world.human(), chosen_weapon_, chosen_legs_, chosen_booster_);
    notice_ = lang_text(lang_, paid ? 560 : 561);
    ordered_at_ = frames_;
    hint_ = 0;
    if (!paid) return;
    line_at_ = frames_;
    sound("release");
}

void Mission::say(std::string text, bool quiet) {
    messages_.push_back(std::move(text));
    if (messages_.size() > kMessages) messages_.pop_front();
    message_frames_ = kMessageStay;
    if (!quiet) sound("window");
}

// The status lines of the view (docs/exploration.md): the base 0x41e23c, a robot 0x4400a4, a bonus 0x492160. Only the
// player's own things are told; lang.ini has a line for a destroyed enemy (14) which the original never shows. A
// lost stage of the base (16, 17) is told where it blows up (advance_effects).
void Mission::announce(const World& world) {
    const std::vector<Robot>& robots = world.robots();
    const MainBase& own = world.base(world.human());
    if (alarm_ > 0) {
        --alarm_;
        if (alarm_ == 0) sound("alarm2");
    }
    // A hit on the own base warns, unless the last warning is too fresh. The line is not repeated below itself.
    ++*since_warning_;
    if (*since_warning_ > warning_pause_ && own.hit == world.ticks()) {
        *since_warning_ = 0;
        std::string line = lang_text(lang_, 18);
        if (messages_.empty() || messages_.back() != line) say(std::move(line));
        sound("alarm2");
        alarm_ = alarm_delay_;
    }

    // By the bonus: speed, defense, weapon, intelligence.
    constexpr int kLines[] = {10, 12, 11, 13};
    constexpr const char* kSounds[] = {"boostspd", "boostdef", "boostwpn", nullptr};
    for (const Pickup& p : world.pickups()) {
        const Robot& r = robots[p.robot];
        if (r.player == world.human()) say(lang_text(lang_, kLines[p.bonus - 1]), true);
        if (const char* taken = kSounds[p.bonus - 1]) sound_at(taken, place_in_world(r));
    }
    for (const Blast& blast : world.blasts())
        if (blast.death && robots[blast.robot].player == world.human()) say(lang_text(lang_, 15));
}

void Mission::advance_hud(const World& world, size_t robots_before) {
    for (size_t i = robots_before; i < world.robots().size(); ++i) {
        const Robot& robot = world.robots()[i];
        if (robot.player != world.human()) {  // 0x4789d9: heard where it is built
            const Tile base = world.base(robot.player).at;
            const float x = base.x * 200.0f + 100, y = base.y * 200.0f + 100;
            if (!robot.unpaid) sound_at("scanner", {x, y, stand(x, y)});
            continue;
        }
        // Both two-legged chassis have the same name, a letter tells them apart.
        const std::string letter = robot.legs == 0 ? " A" : robot.legs == 8 ? " B" : "";
        say(lang_text(lang_, 562) + ": " + lang_text(lang_, 700 + robot.weapon) + " + " +
            lang_text(lang_, 716 + robot.legs) + letter + ".");
        sound("scanner");
    }
    if (!messages_.empty() && --message_frames_ <= 0) {
        messages_.pop_front();
        message_frames_ = kMessageGo;
    }

    const std::deque<Order>& queue = world.orders(world.human());
    int done = 0;
    if (!queue.empty()) {
        const int total = world.build_time(world.human(),
                                           world.cost(queue.front().weapon, queue.front().legs, queue.front().booster));
        done = (total - queue.front().ticks_left) * kProgress / std::max(1, total);
    }
    if (done > progress_) sound("teksty", kScannerVolume);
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
        const Slot& stand = stand_of(chosen_legs_);
        const float down = stand.z + kMiddle.z;
        Part& weapon = weapons_.at(chosen_weapon_);
        const View view = view_of(kMiddle, x, y, scale);
        float top = 0;
        renderer_.clear_depth();
        if (chosen_legs_ == kCubeLegs) {  // unfolded, the weapon at its own height (0x41c301)
            put(cube_.model, kCubeStands, stand.x, stand.y, -down, turn, 0xFFFFFFFFu, false, camera, view);
        } else {
            Part& legs = legs_.at(chosen_legs_);
            const int frame = animation(legs);
            top = legs.model.top[frame % legs.model.top.size()] + weapon.pivot_z + legs.pivot_z;
            put(legs.model, frame, stand.x, stand.y, -down, turn, kShopLight, false, camera, view, &kBuildLight);
        }
        put(weapon.model, animation(weapon), stand.x, stand.y, top - down, turn, kShopLight, false, camera, view,
            &kBuildLight);
    };
    const auto part = [&](Part& shown, const Slot& slot) {
        renderer_.clear_depth();
        put(shown.model, animation(shown), slot.x, slot.y, -slot.z, turn, kShopLight, false, camera_of(slot),
            view_of(slot, x, y, scale), &kBuildLight);
    };
    const int first = world.first_part();
    for (int i = 0; i < kSlots; ++i) {
        if (world.offers_weapon(first + i)) part(weapons_.at(first + i), kWeapons[i]);
        if (!world.offers_legs(first + i)) continue;
        if (first + i != kCubeLegs) {
            part(legs_.at(first + i), kLegs[i]);
            continue;
        }
        // The folded cube, unlit and without its animation (0x41bf87).
        renderer_.clear_depth();
        put(cube_.model, 0, kLegs[i].x, kLegs[i].y, -kLegs[i].z, turn, 0xFFFFFFFFu, false, camera_of(kLegs[i]),
            view_of(kLegs[i], x, y, scale));
    }
    // The boosters of the player stand still and only move in themselves.
    for (int i = 0; i < kBoosters; ++i) {
        if ((owned_ >> i & 1) == 0) continue;
        const Slot& slot = kBoosterSlots[place_of(i, owned_)];
        renderer_.clear_depth();
        // Unlit, unlike the parts: they glow as their textures are.
        put(booster_models_[i], spin_, slot.x, slot.y, -slot.z, 0, 0xFFFFFFFFu, false,
            {slot.heading, slot.pitch, 0, 0, slot.distance}, view_of(slot, x, y, scale), nullptr);
    }
    middle();

    renderer_.clear_depth();
    renderer_.draw_quad(shop_picture_, x, y, 640 * scale, 480 * scale);

    // Two brackets in the colour of the player, one a pixel about the other (adjust.ini: double_sel_frame).
    const int colour = colours_[world.human()][0];
    const auto mark = [&](const Box& box) {
        corners(colour, x, y, scale, box, 5);
        corners(colour, x, y, scale, {box.x1 - 1, box.y1 - 1, box.x2 + 1, box.y2 + 1}, 5);
    };
    mark(kWeaponMarks[chosen_weapon_ - first]);
    mark(kLegsMarks[chosen_legs_ - first]);
    if (chosen_booster_ >= 0) mark(kBoosterMarks[place_of(chosen_booster_, owned_)]);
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
    value(503, 364, world.cost(chosen_weapon_, chosen_legs_, chosen_booster_));
    value(504, 381, world.funds(world.human()));

    if (hint_ != 0) draw_tip(x, y, scale, hint_);
    draw_description(x, y, scale);
    if (pointer_x_ >= 0 && pointer_y_ >= 0)
        renderer_.draw_quad(shop_pointer_, x + (((pointer_x_ - inset_x()) & ~1) - 2) * scale,
                            y + (pointer_y_ - inset_y() - 2) * scale, 32 * scale, 32 * scale);
}

int Mission::part_under(int x, int y) const {
    if (!world_) return -1;
    const int first = world_->first_part();
    for (int i = 0; i < kSlots; ++i) {
        if (inside(kWeapons[i], x, y) && world_->offers_weapon(first + i)) return first + i;
        if (inside(kLegs[i], x, y) && world_->offers_legs(first + i)) return kParts + first + i;
    }
    for (int i = 0; i < kBoosters; ++i)
        if (owned_ >> i & 1 && inside(kBoosterSlots[place_of(i, owned_)], x, y)) return 2 * kParts + i;
    return -1;
}

std::vector<std::string> Mission::description() const {
    if (!building_ || part_ < 0 || frames_ - part_since_ < popup_frames_) return {};
    const Description& part = descriptions_[part_];
    std::vector<std::string> lines{part.name};
    for (const auto& [label, value] : part.rows) lines.push_back(value.empty() ? label : label + " " + value);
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
    const int px = pointer_x_ - inset_x(), py = pointer_y_ - inset_y();
    int left = px, top = py - 15;
    int column = (px + 20) & ~1, row = py + 10;
    int right = (column + 10 + labels + values) & ~1;
    int end = px + yellow_.font->width(part.name) + 2;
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
            mark += (3 - own.stages) * kBarThird + (own.full - own.energy) * kBarThird / own.full;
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
    write(big_, x, y, scale, picture_width_ / 2 - big_.font->width(text) / 2, 201 + inset_y(), text);
    draw_tip(x, y + static_cast<float>(picture_height_ - 480) * scale, scale, 606);
}

void Mission::draw_hud(float x, float y, float scale) {
    if (!world_) return;
    // The money stands at the right edge, the bars in the lower right corner, the robot being built in the lower left.
    const float right = x + static_cast<float>(picture_width_ - 640) * scale;
    const float low = y + static_cast<float>(picture_height_ - 480) * scale;
    draw_energy(right, low, scale);
    if (bases_[world_->human()].state != 0)
        write(yellow_, right, y, scale, 530, 20,
              lang_text(lang_, 504) + ": " + std::to_string(world_->funds(world_->human())));
    for (size_t i = 0; i < messages_.size(); ++i)
        write(red_, x, y, scale, 10, 20 + 20 * static_cast<int>(i), messages_[i]);

    const std::deque<Order>& queue = world_->orders(world_->human());
    if (queue.empty()) return;
    y = low;
    fill(box_red_, x, y, scale, 6, 386, 73, 454);
    for (const int column : {10, 70}) fill(box_line_, x, y, scale, column, 390, column, 450);
    for (const int row : {390, 450, 395 + progress_}) fill(box_line_, x, y, scale, 10, row, 70, row);

    Part& legs = legs_.at(queue.front().legs);
    Part& weapon = weapons_.at(queue.front().weapon);
    const View view = view_of(kPending, x, y, scale);
    const Camera camera{kPendingView, kPending.pitch, 0, 0, kPending.distance};
    const float turn = kPendingHeading * kTurn;
    renderer_.clear_depth();
    put(legs.model, 0, 0, 0, -kPending.z, turn, kShopLight, false, camera, view, &kBuildLight);
    put(weapon.model, 0, 0, 0, legs.model.top[0] + weapon.pivot_z + legs.pivot_z - kPending.z, turn, kShopLight, false,
        camera, view, &kBuildLight);
    write(small_, x, y, scale, 80, 447, std::to_string(queue.size()), 0xFFFF00, false);
}

}  // namespace rr
