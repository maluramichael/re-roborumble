// The shadows of the robots (rr_dx5.exe 0x43ddb0), which only the Direct3D program of the original draws: a square on
// the ground below each robot that shows its weapon from above and darkens what lies there by half.
#include <cmath>

#include "game/light.h"
#include "game/mission.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
// adjust.ini. A square of 200 at 0.005 of its 32 texels a unit: the shadow is as large as the weapon.
constexpr float kHeight = 20;                        // shd_level, over the ground below its middle
constexpr float kHalf = 100, kScale = 0.005f;        // shadow_scale; the half side stands in the program (0xe272d4)
constexpr float kAlienHalf = 300;                    // alien_shadow_size
constexpr float kAlienScale = 0.0023f;               // alien_shadow_scale
constexpr float kAlienDown = -8;                     // alien_shadow_dy, in texels
constexpr float kAlienFlat = 0.8f;                   // alien_shadow_deform
constexpr float kAlienAhead = 40, kAlienAside = 18;  // alien_shadow_disp2, alien_shadow_disp
constexpr float kFlatView = 62;                      // tilted as far as this the camera sees none

}  // namespace

const Scene::Batch& Mission::shadow_of(Part& part, bool alien) {
    if (!part.shadow) {
        std::vector<Position> triangles;
        for (const std::vector<Scene::Point>& points : part.model.frames.front())
            // The model as the original has it, with x and y swapped back.
            for (const Scene::Point& p : points) triangles.push_back({p.y, p.x, p.z});
        part.shadow = make_batch(
            renderer_, alien ? robot_shadow(triangles, kAlienScale, kAlienDown) : robot_shadow(triangles, kScale, 0));
        part.shadow->darkening = true;
    }
    return *part.shadow;
}

void Mission::draw_shadows(const World& world, const View& view) {
    if (std::fabs(camera_.pitch) >= kFlatView) return;
    for (const Robot& robot : world.robots()) {
        if (robot.dead || robot.legs == kCubeLegs) continue;
        const bool alien = robot.legs == kAlienLegs;  // throws its own shadow, not the weapon's
        // Where the middle is out of the picture there is none, except for the large one.
        const std::array<float, 3> middle = project(camera_, view, robot.x, robot.y, 0);
        const float right = view.x + static_cast<float>(view.width) * view.scale;
        const float bottom = view.y + static_cast<float>(view.height) * view.scale;
        if (!alien &&
            (middle[2] <= 0 || middle[0] < view.x || middle[0] > right || middle[1] < view.y || middle[1] > bottom))
            continue;
        // It fades in with a built robot, in the second third of the glow that draw_robots() shows, counted as there.
        const int age = robot.born > 0 ? (world.ticks() - robot.born) * 80 / 3 / 8 : 64;
        if (age <= 32) continue;
        const uint32_t light = age < 64 ? static_cast<uint32_t>(age - 32) * 8 * 0x010101u : 0xFFFFFFu;

        const float half = alien ? kAlienHalf : kHalf, flat = alien ? kAlienFlat : 1;
        const float turn = static_cast<float>(robot.heading + robot.turret + (alien ? 192 : 64)) * kTurn;
        const float ux = std::cos(turn) * half, uy = std::sin(turn) * half, vx = -uy * flat, vy = ux * flat;
        float x = robot.x, y = robot.y;
        if (alien) {
            const float ahead = static_cast<float>(robot.heading) * kTurn, c = std::cos(ahead), s = std::sin(ahead);
            x += c * kAlienAhead - s * kAlienAside;
            y += s * kAlienAhead + c * kAlienAside;
        }
        const float z = height_at(x, y) + kHeight;  // the square stays level on a slope
        const auto corner = [&](float u, float v) {
            const float a = 2 * u - 1, b = 2 * v - 1;
            return Scene::Point{x + a * ux + b * vx, y + a * uy + b * vy, z, u, v, light};
        };
        Scene::Batch square = shadow_of(alien ? legs_.at(robot.legs) : weapons_.at(robot.weapon), alien);
        square.points = {corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 0), corner(1, 1), corner(0, 1)};
        draw_batch(square, camera_, view, false, renderer_);
    }
}

}  // namespace rr
