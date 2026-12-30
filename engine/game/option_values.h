// What the pages under "Einstellungen vornehmen" change (rr_soft.exe 0x4d1e40), with the defaults of the original.
#pragma once
#include "game/sound_settings.h"
#include "re/vk.h"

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

// This game binds only A to Z, 0 to 9 and F1 to F12, not every key re/key_names.h has a name for.
inline bool bindable(int vk) {
    return (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') || (vk >= re::kVkF1 && vk <= re::kVkF12);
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
