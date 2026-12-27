// What the game asks to be heard and how a place in a mission sounds from the camera, as rr_soft.exe works it out
// (docs/exploration.md, "Ton"). Nothing here plays anything.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "game/preview.h"

namespace rr {

// In the world, z upwards.
struct Place {
    float x = 0, y = 0, z = 0;
};

// A sound to start, or one that goes on for as long as it is asked for.
struct Cue {
    std::string name;           // in the archives, "wav/<name>.wav"
    int volume = 0;             // in hundredths of a decibel, 0 or less
    std::optional<Place> at{};  // without a place it sounds the same from everywhere
    // Of a sound that goes along with something or goes on: what it belongs to, 0 for nothing.
    uint32_t source = 0;
};

// In hundredths of a decibel (platform/mixer.h).
struct Loudness {
    int volume = 0, pan = 0;
};

// From this volume down a place is not heard, and what has fallen silent comes back above kHeardAgain.
constexpr int kUnheard = -4000, kHeardAgain = -3000;

// rr_soft.exe 0x51b1cc. The panning is that of the original, which has the sides the wrong way round: what lies on the
// right of the picture is louder on the left. Its reverse_stereo turns that about.
Loudness loudness_at(const Camera& ear, const Place& at);

// What the volume of the effects, 0 to 100, takes off every sound (rr_soft.exe 0x51d6d0).
int effects_volume(int percent);

}  // namespace rr
