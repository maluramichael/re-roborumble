// The keys of a mission beside the commands of the robots (rr_soft.exe 0x4046f4): help, pause, cameras and the
// screenshot, and what help and pause draw over the picture (0x40b28f, 0x476480).
#include <cmath>

#include "assets/text.h"
#include "game/mission.h"
#include "re/vk.h"

namespace rr {
namespace {

constexpr int kKeyboardHelp = 810;  // of lang.ini: key and what it does, in turns, until a text that starts with '.'
constexpr int kPauseText = 998;

}  // namespace

void Mission::fly_to(const Camera& camera) {
    from_ = camera_;
    to_ = camera;
    flight_ = 0;
}

void Mission::key_command(int key, const std::set<int>& held) {
    const bool ctrl = held.count(re::kVkControl) != 0;
    if (key == 'P') paused_ = !paused_;
    if (key == 'D') picture_due_ = true;
    // rr_dx5.exe 0x4050cc, 0x4050dd and 0x4051b4. That program takes M only after a check of its own (0xd1eab8).
    if (key == 'F') options_.filter = !options_.filter;
    if (key == 'M') options_.mipmaps = !options_.mipmaps;
    if (key == 'S') options_.shadows = !options_.shadows;
    if (key == re::kVkF1 && !ctrl) help_ = !help_;
    // Ctrl+F1 to F4: to the base of a player while it stands, with heading and height as they are (0x407130).
    if (ctrl && key >= re::kVkF1 && key <= re::kVkF4) {
        const Base& base = bases_.at(static_cast<size_t>(key - re::kVkF1));
        if (base.state != 0) fly_to({camera_.heading, camera_.pitch, base.x, base.y, camera_.z});
    } else if (key == re::kVkF4) {  // half a turn (0x406ee0)
        fly_to({static_cast<float>((static_cast<int>(camera_.heading) + 128) & 255), camera_.pitch, camera_.x,
                camera_.y, camera_.z});
    }
    // F5 to F8 go to a camera, with Shift they keep the one on screen (0x409a18).
    if (key >= re::kVkF5 && key <= re::kVkF8) {
        const int slot = key - re::kVkF5;
        std::optional<Camera>& stored = stored_.at(static_cast<size_t>(slot));
        const bool keep = held.count(re::kVkShift) != 0;
        if (!keep && !stored) return;
        if (keep)
            stored = camera_;
        else
            fly_to(*stored);
        std::string text =
            lang_text(lang_, keep ? 20 : 21);  // "Kameraposition %d gespeichert", "... wiederhergestellt"
        if (const size_t at = text.find("%d"); at != std::string::npos) text.replace(at, 2, std::to_string(slot + 1));
        say(std::move(text));
    }
}

// Every second pixel goes black while help or pause are up; the help does not stop the game.
void Mission::draw_overlay(float x, float y, float scale) {
    if (!paused_ && !help_) return;
    // The checkerboard repeats over a larger picture; help and pause stand in its middle.
    const float right = x + static_cast<float>(picture_width_) * scale;
    const float bottom = y + static_cast<float>(picture_height_) * scale;
    const float u = static_cast<float>(picture_width_) / 640, v = static_cast<float>(picture_height_) / 480;
    const Vertex a{x, y, 0, 0}, b{right, y, u, 0}, c{right, bottom, u, v}, d{x, bottom, 0, v};
    const Vertex dim[] = {a, b, c, a, c, d};
    renderer_.draw(dim_texture_, dim, 6);
    x += static_cast<float>(inset_x()) * scale;
    y += static_cast<float>(inset_y()) * scale;
    if (help_ && modern_.on) {
        draw_modern_help(x, y, scale);
    } else if (help_) {
        for (int i = 0;; i += 2) {
            const std::string key = lang_text(lang_, kKeyboardHelp + i);
            if (key.empty() || key.front() == '.') break;
            const int row = 40 + 20 * (i / 2);
            const std::string does = lang_text(lang_, kKeyboardHelp + i + 1);
            write(red_, x, y, scale, 180 - red_.font->width(key), row, key);
            write(yellow_, x, y, scale, 190, row + 1, does);
        }
    } else {
        const std::string text = lang_text(lang_, kPauseText);
        const int left = 320 - big_.font->width(text) / 2;
        write(big_, x, y, scale, left + 2, 242, text, 0x000000, false);
        write(big_, x, y, scale, left, 240, text, 0xFFFFFF, false);
    }
}

}  // namespace rr
