// What the pages under "Einstellungen vornehmen" change (rr_soft.exe 0x4d1e40), with the defaults of the original.
#pragma once
#include <string>
#include <string_view>

#include "game/sound_settings.h"

namespace rr {

// How fast the keys and the edges move the camera, 0 to 100 (adjust.ini).
struct CameraSpeeds {
    int scroll = 55, rotate = 50, zoom = 50;
};

// The window: window_mode and resolution of roborumble.ini, as the launcher and the F10 menu offer them.
constexpr const char* kWindowModes[] = {"window", "borderless"};
// What stands beside the 640x480 pictures: borders of roborumble.ini.
constexpr const char* kBorders[] = {"blur", "black"};
// "auto": the largest whole multiple of 640x480 that fits the desktop. Any other WxH may stand in the file.
constexpr const char* kWindowSizes[] = {"auto",     "640x480",   "800x600",   "1024x768",  "1280x720", "1280x960",
                                        "1600x900", "1920x1080", "2560x1440", "3440x1440", "3840x2160"};

// The optional modern set of mouse and keys (modern_controls of roborumble.ini), which the original has not. The keys
// are virtual key codes; key_up and the others of the file name them.
struct ModernControls {
    bool on = false;
    int up = 'W', left = 'A', down = 'S', right = 'D';
    int attack_move = 'Q';
    int screenshot = 0x7B;  // F12: D, the key of the original, moves the view here
};

// The name of a key that can be bound ("A", "7", "F12"), empty for every other one.
inline std::string key_name(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, static_cast<char>(vk));
    if (vk >= 0x70 && vk <= 0x7B) return "F" + std::to_string(vk - 0x6F);
    return {};
}

// The key of such a name, in small letters too, -1 if it names none.
inline int key_code(std::string_view name) {
    std::string wanted(name);
    for (char& c : wanted)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    for (int vk = '0'; vk <= 0x7B; ++vk)
        if (!wanted.empty() && key_name(vk) == wanted) return vk;
    return -1;
}

// The page of the picture. rr_dx5.exe starts with the three switches on; the software renderer, which the engine draws
// like, has none of them, so they are off here.
struct PictureOptions {
    bool filter = false, mipmaps = false, shadows = false;  // the last: of the robots
    int gamma = 25;                                         // the slider, 0 to 100
    // 0.5 to 2.5, and 1 changes nothing (rr_dx5.exe 0x4d1b90).
    float gamma_value() const { return 0.5f + static_cast<float>(gamma) / 50; }
    bool operator==(const PictureOptions& other) const {
        return filter == other.filter && mipmaps == other.mipmaps && shadows == other.shadows && gamma == other.gamma;
    }
};

struct OptionValues {
    SoundSettings sound;
    CameraSpeeds camera;
    ModernControls modern;
    PictureOptions picture;
};

}  // namespace rr
