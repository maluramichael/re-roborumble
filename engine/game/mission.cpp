#include "game/mission.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <stdexcept>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/text.h"
#include "assets/texture.h"

namespace rr {
namespace {

constexpr float kTurn = 6.2831853f / 256;
constexpr float kCell = 200;
constexpr int kBases = 4;
constexpr size_t kBaseRecord = 0x8c;
// The pitch the camera keeps without free_camera, and where the flight to the base starts.
constexpr float kLowestPitch = -35, kHighestPitch = -10, kFlightPitch = -45, kFlightHeading = 128;
constexpr int kRingFrames = 200;

std::map<std::string, float> ini_values(const std::vector<uint8_t>& data) {
    std::map<std::string, float> values;
    for (const std::string& line : text_lines(data)) {
        const size_t equals = line.find('=');
        if (equals != std::string::npos)  // the first one counts
            values.emplace(trimmed(line.substr(0, equals)), std::strtof(line.c_str() + equals + 1, nullptr));
    }
    return values;
}

float value(const std::map<std::string, float>& values, const char* key) {
    const auto found = values.find(key);
    if (found == values.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
    return found->second;
}

// A heading of the original is a byte, halves round to even.
float heading_of(float angle) {
    return static_cast<float>(static_cast<int>(std::nearbyint(angle)) & 255);
}

}  // namespace

Controls controls_of(const std::set<int>& keys, int x, int y) {
    const auto held = [&](int vk) { return keys.count(vk) != 0; };
    const bool inside = x >= 0 && y >= 0 && x < 640 && y < 480;
    Controls c;
    c.left = held(0x25) || (inside && x < 5);
    c.up = held(0x26) || (inside && y < 5);
    c.right = held(0x27) || (inside && x >= 635);
    c.down = held(0x28) || (inside && y >= 475);
    c.turn_left = held(0x2E);   // Del
    c.turn_right = held(0x22);  // Page Down
    c.zoom_in = held(0x2D);     // Insert
    c.zoom_out = held(0x21);    // Page Up
    c.tilt_up = held(0x24);     // Home
    c.tilt_down = held(0x23);   // End
    return c;
}

CameraRules parse_camera_rules(const std::vector<uint8_t>& adjust_ini) {
    const std::map<std::string, float> v = ini_values(adjust_ini);
    return {value(v, "zoom_speed"),        value(v, "rotate_speed"), value(v, "rotate_speed_factor"),
            value(v, "scroll_speed"),      value(v, "view_speed"),   value(v, "view_accuracy"),
            value(v, "max_zoom"),          value(v, "min_zoom"),     value(v, "board_frame"),
            value(v, "camera_move_speed"), value(v, "camera_z"),     value(v, "camera_view_angle"),
            value(v, "camera_rot_angle")};
}

void steer(Camera& camera, const Controls& c, const CameraRules& r, int width, int height) {
    const float turn = r.rotate_speed * r.rotate_speed_factor;
    camera.heading = heading_of(camera.heading + (c.turn_left ? turn : 0) - (c.turn_right ? turn : 0));
    if (c.zoom_in && camera.z < -r.max_zoom) camera.z += r.zoom_speed;
    if (c.zoom_out && camera.z > -r.min_zoom) camera.z -= r.zoom_speed;
    const float tilt = (c.tilt_up ? r.view_speed : 0) - (c.tilt_down ? r.view_speed : 0);
    camera.pitch = std::min(std::max(std::nearbyint(camera.pitch + tilt), kLowestPitch), kHighestPitch);

    // The farther away the eye, the faster the ground goes by.
    const float step = r.scroll_speed * -camera.z * 0.001f;
    const auto go = [&](bool pressed, float towards) {
        if (!pressed) return;
        const float angle = (camera.heading + towards) * kTurn;
        camera.x -= std::sin(angle) * step;
        camera.y -= std::cos(angle) * step;
    };
    go(c.left, 64);
    go(c.right, -64);
    go(c.up, 0);
    go(c.down, 128);

    const auto round = [&](float v) {
        return static_cast<float>(std::nearbyint(static_cast<double>(v) * r.view_accuracy) / r.view_accuracy);
    };
    const auto keep = [&](float v, int cells) {
        return std::max(std::min(v, kCell * (cells - 1) + r.board_frame), -r.board_frame);
    };
    camera.x = keep(round(camera.x), width);
    camera.y = keep(round(camera.y), height);
    camera.z = round(camera.z);
}

std::vector<Base> parse_lgd(const std::vector<uint8_t>& data) {
    if (data.size() < kBases * kBaseRecord) throw std::runtime_error(".lgd: too short");
    std::vector<Base> bases(kBases);
    for (int i = 0; i < kBases; ++i) {
        const uint8_t* record = data.data() + i * kBaseRecord;
        bases[i].state = record[0];
        std::memcpy(&bases[i].x, record + 0x0c, 3 * sizeof(float));
        std::memcpy(&bases[i].rings, record + 0x28, sizeof(int32_t));
    }
    return bases;
}

Mission::Animated Mission::load_animated(const PakSet& paks, const std::string& model, const std::string& animation,
                                         float scale, int level) const {
    const Model mesh = load_model(paks, model + ".msh");
    const Animation moves = parse_animation(paks.read(animation));
    if (mesh.materials.empty() || moves.frames.empty()) throw std::runtime_error(model + ": nothing to draw");

    // The glow is drawn at one light level of the palette: level of 15.
    Image image = decode_3df(paks.read("txt/" + mesh.materials.front().texture + ".3df"));
    for (uint32_t& texel : image.pixels) {
        uint32_t lit = texel & 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) lit |= (texel >> shift & 255) * level / 15 << shift;
        texel = lit;
    }
    Animated out;
    out.batch = make_batch(renderer_, image);

    for (const auto& frame : moves.frames) {
        std::vector<Scene::Point> points;
        float lowest = 0;
        for (const MeshObject& part : mesh.objects) {
            const auto name = std::find(moves.objects.begin(), moves.objects.end(), part.name);
            if (name == moves.objects.end()) continue;
            const std::array<float, 12>& m = frame[name - moves.objects.begin()];
            for (const Face& face : part.faces)
                for (const uint16_t index : face.vertex) {
                    const MeshVertex& v = part.vertices.at(index);
                    // Out of the axes of the object, into those of the frame.
                    const float d[3] = {v.x - part.point[0], v.y - part.point[1], v.z - part.point[2]};
                    float local[3];
                    for (int i = 0; i < 3; ++i)
                        local[i] =
                            d[0] * part.matrix[3 * i] + d[1] * part.matrix[3 * i + 1] + d[2] * part.matrix[3 * i + 2];
                    float at[3];
                    for (int i = 0; i < 3; ++i)
                        at[i] = (local[0] * m[i] + local[1] * m[3 + i] + local[2] * m[6 + i] + m[9 + i]) * scale;
                    // The original draws these with x and y swapped and stands them on their lowest point.
                    lowest = points.empty() ? at[2] : std::min(lowest, at[2]);
                    points.push_back({at[1], at[0], at[2], v.u, v.v});
                }
        }
        // Every frame stands on the height it is drawn at.
        for (Scene::Point& p : points) p.z -= lowest;
        out.frames.push_back(std::move(points));
    }
    return out;
}

Mission::Mission(const PakSet& paks, int side, int level, Renderer& renderer) : renderer_(renderer) {
    const std::string letter = side == 0 ? "a" : "b";
    const std::string name = letter + (level < 10 ? "-0" : "-") + std::to_string(level);
    const std::map<std::string, float> v = ini_values(paks.read("adjust.ini"));
    rules_ = parse_camera_rules(paks.read("adjust.ini"));

    const Map map = load_map(paks, name);
    width_ = map.field.width;
    height_ = map.field.height;
    bases_ = parse_lgd(paks.read("maps/" + name + "/" + name + ".lgd"));
    scene_ = load_scene(paks, name, renderer);
    if (side < 0 || side >= kBases || bases_[side].state == 0) throw std::runtime_error(name + ": no own base");

    ring_x_ = value(v, "main_base_displacement_x");
    ring_y_ = value(v, "main_base_displacement_y");
    ring_z_ = value(v, "main_base_level");
    diamond_z_ = value(v, "cukierek_level");
    diamond_speed_ = value(v, "cukierek_rotate_speed");
    // The original takes the top twelve bits of the colour alpha << 24 | white, with their sign, as the light level.
    const uint32_t alpha = static_cast<uint32_t>(value(v, "base_alpha"));
    const int shade = static_cast<int>((static_cast<int32_t>(alpha << 24 | 0xFFFFFF) >> 20 & 0x1E00) >> 9);
    const float base_scale = value(v, "main_base_load_scale"), diamond_scale = value(v, "cukierek_load_scale");
    for (const char* colour : {"r", "y", "g"}) {
        const std::string model = std::string("effect/base/baza_") + colour;
        rings_.push_back(load_animated(paks, model, model + ".msa", base_scale, shade));
    }
    for (int i = 1; i <= kBases; ++i)
        diamonds_.push_back(
            load_animated(paks, "effect/romb/romb-" + std::to_string(i), "effect/romb/romb.msa", diamond_scale, shade));
    black_ = renderer.add_texture({1, 1, {0xFF000000u}});

    // Above the own base, turned as adjust.ini says: not as the first camera of the .seq, which the preview uses.
    const Base& own = bases_[side];
    to_ = {rules_.camera_rot_angle, rules_.camera_view_angle, own.x, own.y, rules_.camera_z};
    const int half_width = width_ / 2, half_height = height_ / 2;  // whole cells
    from_ = {kFlightHeading, kFlightPitch, static_cast<float>(half_width) * kCell,
             static_cast<float>(half_height) * kCell, rules_.camera_z * 1.5f};
    camera_ = from_;
}

void Mission::look(const Camera& camera) {
    camera_ = camera;
    flight_ = 1;
}

void Mission::frame(const Controls& controls) {
    ++frames_;
    if (!flying()) return steer(camera_, controls, rules_, width_, height_);
    flight_ = std::min(flight_ + rules_.camera_move_speed, 1.0f);
    const float t = std::sin(flight_ * 1.5707963f);
    const auto between = [t](float from, float to) { return from + (to - from) * t; };
    // The short way round.
    const float turn = std::remainder(to_.heading - from_.heading, 256.0f);
    camera_ = {heading_of(from_.heading + turn * t), std::nearbyint(between(from_.pitch, to_.pitch)),
               between(from_.x, to_.x), between(from_.y, to_.y), between(from_.z, to_.z)};
}

void Mission::glow(Animated& model, float x, float y, float z, int frame, float turn, const View& view) {
    const float c = std::cos(turn), s = std::sin(turn);
    model.batch.points = model.frames[frame % model.frames.size()];
    for (Scene::Point& p : model.batch.points) {
        const float px = p.x, py = p.y;
        p.x = x + px * c - py * s;
        p.y = y + px * s + py * c;
        p.z += z;
    }
    draw_batch(model.batch, camera_, view, true, renderer_);
}

void Mission::draw(float x, float y, float scale) {
    // Columns 2 to 636 and rows 2 to 476 are shown, as by the original. Its focal length of 637 and the place of the
    // picture are fitted against its pictures, not read from the exe.
    const View view{637, 477, x + 1.625f * scale, y + 1.0f * scale, scale};
    draw_scene(scene_, camera_, view, renderer_);
    for (int i = 0; i < kBases; ++i) {
        const Base& base = bases_[i];
        if (base.state == 0) continue;
        if (base.state == 3)
            for (int k = 0; k < std::min<int>(base.rings, static_cast<int>(rings_.size())); ++k)
                glow(rings_[k], base.x + ring_x_, base.y + ring_y_, -(base.z + ring_z_), frames_ % kRingFrames, 0,
                     view);
        // The heights of the original count downwards.
        const float turn = heading_of(frames_ * diamond_speed_) * kTurn;
        glow(diamonds_[i], base.x, base.y, -diamond_z_, frames_, turn, view);
    }
    const float left = x + 2 * scale, top = y + 2 * scale, right = x + 637 * scale, bottom = y + 477 * scale;
    constexpr float kFar = 4096;
    renderer_.draw_quad(black_, left - kFar, top - kFar, kFar, 2 * kFar);
    renderer_.draw_quad(black_, right, top - kFar, kFar, 2 * kFar);
    renderer_.draw_quad(black_, left, top - kFar, right - left, kFar);
    renderer_.draw_quad(black_, left, bottom, right - left, kFar);
}

}  // namespace rr
