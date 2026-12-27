#include "game/hearing.h"

#include <algorithm>
#include <cmath>

namespace rr {
namespace {

constexpr double kTurn = 6.283185307179586 / 256;
// adjust.ini: sound_attenuation 1.2, over the 0.00015 of the code; and what is full volume up close.
constexpr double kFalloff = 0.00015 * 1.2;
constexpr int kNearby = 200;
constexpr double kPanLevel = -5000;  // adjust.ini: sound_pan_level

}  // namespace

Loudness loudness_at(const Camera& ear, const Place& at) {
    const double dx = at.x - ear.x, dy = at.y - ear.y;
    // The volume counts from the point over the ground the camera is about, as high as it is far away.
    const double height = -ear.z, up = at.z - height;
    Loudness out;
    out.volume = static_cast<int>(
        std::clamp<double>(kNearby - std::nearbyint((dx * dx + dy * dy + up * up) * kFalloff), -10000, 0));
    // The sides count from the eye itself, which leans back by the pitch.
    const double tilt = -ear.pitch * kTurn, heading = ear.heading * kTurn;
    const double back = height * std::sin(tilt);
    const double ex = dx - back * std::sin(heading), ey = dy - back * std::cos(heading);
    const double ez = at.z - height * std::cos(tilt);
    const double far_off = std::sqrt(ex * ex + ey * ey + ez * ez);
    const double right = ex * std::cos(heading) - ey * std::sin(heading);
    if (far_off > 0) out.pan = static_cast<int>(std::nearbyint(kPanLevel * right / far_off));
    return out;
}

int effects_volume(int percent) {
    return -(1 << (1300 - 13 * std::clamp(percent, 0, 100)) / 100);
}

}  // namespace rr
