// The pages under "Einstellungen vornehmen": the value beside a setting and the sliders. Positions and sizes are those
// of the original, measured on its picture; how a slider moves is rr_soft.exe 0x4d1e40.
#include <algorithm>

#include "assets/text.h"
#include "game/menu.h"

namespace rr {
namespace {

constexpr int kBarWidth = 51, kBarHeight = 16;
constexpr uint32_t kBlack = 0xFF000000u, kYellow = 0xFFFFFF00u;

void fill(Image& to, int left, int top, int width, int height, uint32_t colour) {
    for (int y = std::max(top, 0); y < std::min(top + height, to.height); ++y)
        for (int x = std::max(left, 0); x < std::min(left + width, to.width); ++x)
            to.pixels[static_cast<size_t>(y) * to.width + x] = colour;
}

}  // namespace

int* Menu::slider(const std::string& setting) {
    if (setting == "sound_fx_volume") return &options_.sound.effects;
    if (setting == "music_volume") return &options_.sound.music;
    if (setting == "scroll_speed") return &options_.camera.scroll;
    if (setting == "rotate_speed") return &options_.camera.rotate;
    if (setting == "zoom_speed") return &options_.camera.zoom;
    if (setting == "gamma") return &options_.picture.gamma;
    return nullptr;
}

bool* Menu::toggle(const std::string& setting) {
    if (setting == "sound_reverse") return &options_.sound.reverse_stereo;
    if (setting == "filtering") return &options_.picture.filter;
    if (setting == "mipmaps") return &options_.picture.mipmaps;
    if (setting == "shadows") return &options_.picture.shadows;
    return nullptr;
}

void Menu::hold_slider(int line, int direction) {
    if (!slider(talk_.choices[static_cast<size_t>(line)].setting)) return;
    held_ = direction;
    move_slider();
}

void Menu::right_click(int x, int y) {
    move(x, y);
    const int line = line_at(y);
    if (screen_ == Screen::kTalk && line >= 0) hold_slider(line, 1);
}

void Menu::release() {
    // The effects are heard at their new volume when the button is let go.
    if (held_ && selected_ >= 0 && talk_.shown &&
        talk_.choices[static_cast<size_t>(selected_)].setting == "sound_fx_volume")
        sounds_.emplace_back("wav/menu1.wav");
    held_ = 0;
}

void Menu::move_slider() {
    if (selected_ < 0 || !talk_.shown || selected_ >= static_cast<int>(talk_.choices.size())) return;
    int* value = slider(talk_.choices[static_cast<size_t>(selected_)].setting);
    if (!value) return;
    const int next = std::clamp(*value + held_, 0, 100);
    if (next == *value) return;
    *value = next;
    options_changed_ = dirty_ = true;
}

void Menu::paint_setting(const std::string& setting, const Box& box, int baseline, const Font& font) {
    if (const int* value = slider(setting)) {
        const int left = box.right - 66, top = baseline - 15;
        fill(picture_, left, top, kBarWidth, kBarHeight, kBlack);
        fill(picture_, left, top, *value / 2 + 1, kBarHeight, kYellow);
        return;
    }
    // Bump mapping and the scroll mode read "inaktiv" in both programs of the original (rr_dx5.exe 0x4d1b5c).
    const bool* on = toggle(setting);
    const int number = !on ? 802 : *on ? 531 : 530;
    const std::string value = lang_text(lang_, number);
    font.draw(picture_, box.right - 26 - font.width(value), baseline, value);
}

}  // namespace rr
