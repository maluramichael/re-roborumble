// What the pages under "Einstellungen vornehmen" change (rr_soft.exe 0x4d1e40), with the defaults of the original.
#pragma once
#include "game/sound_settings.h"

namespace rr {

// How fast the keys and the edges move the camera, 0 to 100 (adjust.ini).
struct CameraSpeeds {
    int scroll = 55, rotate = 50, zoom = 50;
};

struct OptionValues {
    SoundSettings sound;
    CameraSpeeds camera;
};

}  // namespace rr
