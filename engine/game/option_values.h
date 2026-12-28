// What the pages under "Einstellungen vornehmen" change (rr_soft.exe 0x4d1e40), with the defaults of the original.
#pragma once
#include "game/sound_settings.h"

namespace rr {

// How fast the keys and the edges move the camera, 0 to 100 (adjust.ini).
struct CameraSpeeds {
    int scroll = 55, rotate = 50, zoom = 50;
};

// The window: window_mode and resolution of roborumble.ini, as the launcher and the F10 menu offer them.
constexpr const char* kWindowModes[] = {"window", "borderless"};
// "auto": the largest whole multiple of 640x480 that fits the desktop. Any other WxH may stand in the file.
constexpr const char* kWindowSizes[] = {"auto",     "640x480",   "800x600",   "1024x768",  "1280x720", "1280x960",
                                        "1600x900", "1920x1080", "2560x1440", "3440x1440", "3840x2160"};

struct OptionValues {
    SoundSettings sound;
    CameraSpeeds camera;
};

}  // namespace rr
