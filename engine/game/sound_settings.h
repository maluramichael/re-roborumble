#pragma once

namespace rr {

// Of roborumble.ini, with the defaults of the original (MusicVolume and SoundFXVolume of its rrumble.ini).
struct SoundSettings {
    int music = 30, effects = 95;  // 0 to 100
    bool reverse_stereo = false;   // the sides as they are in the picture, the original has them swapped
};

}  // namespace rr
