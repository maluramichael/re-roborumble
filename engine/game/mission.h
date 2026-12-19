// The view of a mission: the map with the main bases and their vortex, the robots, the camera and its flight to the
// own base at the start. No commands yet. The numbers come from adjust.ini and reflux.ini, the behaviour is read from
// rr_soft.exe (docs/exploration.md).
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "assets/map.h"
#include "assets/pak.h"
#include "game/preview.h"
#include "game/world.h"

namespace rr {

// What steers the camera, as held down in one frame of the game.
struct Controls {
    bool left = false, right = false, up = false, down = false;
    bool turn_left = false, turn_right = false, zoom_in = false, zoom_out = false, tilt_up = false, tilt_down = false;
};

// The keys held (virtual key codes) and the pointer in the 640x480 picture: arrows and the edges of the picture scroll,
// Del and Page Down turn, Insert and Page Up zoom, Home and End tilt. A pointer outside the picture does nothing.
Controls controls_of(const std::set<int>& keys, int x, int y);

// The camera values of adjust.ini. Throws std::runtime_error if one is missing.
struct CameraRules {
    float zoom_speed, rotate_speed, rotate_speed_factor, scroll_speed, view_speed, view_accuracy;
    float max_zoom, min_zoom, board_frame, camera_move_speed, camera_z, camera_view_angle, camera_rot_angle;
};
CameraRules parse_camera_rules(const std::vector<uint8_t>& adjust_ini);

// One frame of the game on a map of width x height cells.
void steer(Camera& camera, const Controls& controls, const CameraRules& rules, int width, int height);

// The frames the game runs per second. The original has no limit of its own and runs with the screen.
// ponytail: fixed; measure the original on a real screen if the speed of camera and vortex feels wrong.
constexpr int kFramesPerSecond = 60;

class Mission {
public:
    // Mission level of a side (0 Red Star, 1 Terraflux). The textures go into the renderer, which also draws.
    // Throws std::runtime_error.
    Mission(const PakSet& paks, int side, int level, Renderer& renderer);

    // One frame of the game, with 5 ticks of the world in 8 frames. The controls have no effect while the camera still
    // flies to the base.
    void frame(const Controls& controls);
    // The 640x480 picture at (x, y) of the open frame, scale times as large, black around it.
    void draw(float x = 0, float y = 0, float scale = 1);

    // The robots and their rules; null in a mission without rules yet, which shows none.
    World* world() { return world_ ? &*world_ : nullptr; }

    const Camera& camera() const { return camera_; }
    bool flying() const { return flight_ < 1; }
    // Puts the camera somewhere and ends the flight.
    void look(const Camera& camera);
    // The number of the frame on screen, which the vortex and the diamonds turn with.
    int frames() const { return frames_; }
    void set_frames(int frames) { frames_ = frames; }

private:
    // A model whose parts move with its .msa.
    struct Animated {
        // Per frame a triangle list for every material, about the origin of the model.
        std::vector<std::vector<std::vector<Scene::Point>>> frames;
        std::vector<float> top;             // per frame the height of the highest vertex of the .msh
        std::vector<Scene::Batch> batches;  // one per material
    };
    // The weapon or the legs of a robot, from reflux.ini.
    struct Part {
        Animated model;
        float pivot_z = 0;
        int loop_begin = 0, loop_end = 30;  // the frames a walk repeats
    };
    Animated load_animated(const PakSet& paks, const std::string& model, const std::string& animation, float scale,
                           int level) const;
    Part load_part(const PakSet& paks, const std::vector<uint8_t>& reflux, const std::string& section) const;
    // One frame of the model, turned about its origin and put at (x, y, z).
    void put(Animated& model, int frame, float x, float y, float z, float turn, uint32_t light, bool glow,
             const View& view);
    uint32_t robot_light(float x, float y) const;
    void draw_robots(const World& world, const View& view);

    Renderer& renderer_;
    CameraRules rules_{};
    Scene scene_;
    int width_ = 0, height_ = 0;  // of the map, in cells
    std::vector<Base> bases_;
    std::vector<Animated> rings_, diamonds_;
    std::optional<World> world_;
    std::map<int, Part> weapons_, legs_;  // by their number in reflux.ini
    float light_mult_ = 0, ambient_ = 0;  // of the robots
    int ticks_due_ = 0;                   // eighths of a tick
    float ring_x_ = 0, ring_y_ = 0, ring_z_ = 0, diamond_z_ = 0, diamond_speed_ = 0;
    int black_ = 0;
    Camera camera_{}, from_{}, to_{};
    float flight_ = 0;  // 0 to 1
    int frames_ = 0;
};

}  // namespace rr
