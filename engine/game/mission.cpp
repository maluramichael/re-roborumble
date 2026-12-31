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
#include "game/storm_drain.h"

namespace rr {
namespace {

constexpr float kInfectorLevel = 60;  // adjust.ini: infector_level

constexpr float kTurn = 6.2831853f / 256;
// The pitch the camera keeps without free_camera, and where the flight to the base starts.
constexpr float kLowestPitch = -35, kHighestPitch = -10, kFlightPitch = -45, kFlightHeading = 128;
constexpr int kRingFrames = 200;
float value(const std::map<std::string, std::string>& values, const char* key) {
    const auto found = values.find(key);
    if (found == values.end()) throw std::runtime_error(std::string("adjust.ini: no ") + key);
    return real_number(found->second, std::string("adjust.ini: ") + key);
}

// A heading of the original is a byte, halves round to even.
float heading_of(float angle) {
    return static_cast<float>(static_cast<int>(std::nearbyint(angle)) & 255);
}

// The light of a model from six sides (rr_soft.exe 0x425870), in 15 steps each: a corner takes of each axis the light
// of the side its normal looks to, as far as it does, and adds that to the light it has; 15 steps are white. The build
// screen lights from three sides, measured on pictures of the original. ponytail: the smoothing groups of the faces are
// ignored, corners on one spot share their light.
void shade(std::vector<Scene::Point>& points, const Sides& sides) {
    std::map<std::array<float, 3>, std::array<float, 3>> sums;
    for (size_t t = 0; t + 2 < points.size(); t += 3) {
        const Scene::Point &a = points[t], &b = points[t + 1], &c = points[t + 2];
        const std::array<float, 3> u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
        const std::array<float, 3> n{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
        const float length = std::hypot(n[0], n[1], n[2]);
        if (length == 0) continue;
        for (const Scene::Point* p : {&a, &b, &c}) {
            std::array<float, 3>& sum = sums[{p->x, p->y, p->z}];
            for (int i = 0; i < 3; ++i) sum[i] += n[i] / length;
        }
    }
    for (Scene::Point& p : points) {
        const std::array<float, 3> n = sums[{p.x, p.y, p.z}];
        const float length = std::hypot(n[0], n[1], n[2]);
        uint32_t light = 0;
        for (int shift = 0; shift < 24; shift += 8) {
            int steps = 0;
            for (int axis = 0; length > 0 && axis < 3; ++axis) {
                const uint32_t side = sides[2 * axis + (n[axis] < 0)];
                steps += static_cast<int>(static_cast<float>(side >> (shift + 4) & 15) * std::fabs(n[axis]) / length);
            }
            const uint32_t added = 17u * static_cast<uint32_t>(std::min(steps, 15));
            light |= std::min(255u, (p.light >> shift & 255) + added) << shift;
        }
        p.light = light;
    }
}

// A glow is drawn at one light level of the palette: level of 15.
Image darkened(Image image, int level) {
    for (uint32_t& texel : image.pixels) {
        uint32_t lit = texel & 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) lit |= (texel >> shift & 255) * level / 15 << shift;
        texel = lit;
    }
    return image;
}

// The original hands no face that looks away to the rasterizer, judged with one line of sight for the whole model. With
// depth that shows the same, a glow does not.
void cull(std::vector<Scene::Point>& points, const std::array<float, 3>& sight) {
    size_t kept = 0;
    for (size_t t = 0; t + 2 < points.size(); t += 3) {
        const Scene::Point &a = points[t], &b = points[t + 1], &c = points[t + 2];
        const std::array<float, 3> u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
        const float towards = sight[0] * (u[1] * v[2] - u[2] * v[1]) + sight[1] * (u[2] * v[0] - u[0] * v[2]) +
                              sight[2] * (u[0] * v[1] - u[1] * v[0]);
        if (towards >= 0) continue;
        std::copy_n(points.begin() + t, 3, points.begin() + kept);
        kept += 3;
    }
    points.resize(kept);
}

// What the computers of Red Star build (ai.cpp), as far as the mission does not offer it to the player as well.
// The original draws no booster on a robot.
void red_star_parts(int level, std::set<int>& weapons, std::set<int>& legs) {
    if (level == 2) weapons.insert({8, 9}), legs.insert({8, 12});
    if (level == 3) weapons.insert({8, 9, 10}), legs.insert(8);
    if (level == 7) weapons.insert(8), legs.insert(8);
    if (level == 9) weapons.insert({8, 9, 10, 11}), legs.insert({8, 11, 12, 13});
    if (level == 10) weapons.insert({8, 9, 10, 11}), legs.insert({11, 13});
    if (level == 11) weapons.insert({9, 11}), legs.insert(kCubeLegs);
    if (level == 13) weapons.insert({8, 9, 10, 11, kDisturberHead}), legs.insert({8, 9, 11});
    if (level == 14) weapons.insert({8, 9, 10, 11, kDisturberHead}), legs.insert({0, 11});
    if (level == 15) weapons.insert({8, 9, 10, 11, kHolo, kInfector}), legs.insert({8, 11, 12, 13});
    // No robot of a .ir and nothing Red Star offers has a jet pack.
    // assumption: the computers of the last missions use them (docs/spielwissen.md, mission 14)
    if (level >= 14) legs.insert(kJetPack);
    weapons.insert(kNitro);  // Red Star never offers it, but the tests place it there
}

// The same for Terraflux (terraflux_<n>.cpp).
void terraflux_parts(int level, std::set<int>& weapons, std::set<int>& legs) {
    if (level == 2) weapons.insert({kChainGun, kHoming}), legs.insert(kTwoLegsFirepower);
    if (level == 4) weapons.insert({kRockets, kHoming}), legs.insert({kTwoLegsFirepower, kFourLegs, kKangaroo});
    if (level == 5) weapons.insert({kRockets, kMagneton}), legs.insert(kFourLegs);
    if (level == 6) weapons.insert({kChainGun, kRockets, kMagneton}), legs.insert(kTwoLegsFirepower);
    if (level == 7)
        weapons.insert({kRockets, kHoming, kMines}),
            legs.insert({kTwoLegsFirepower, kFourLegs, kKangaroo, kCaterpillar});
}

}  // namespace

Controls controls_of(const std::set<int>& keys, int x, int y, int width, int height, const ModernControls& modern) {
    const auto held = [&](int vk) { return keys.count(vk) != 0; };
    const bool inside = x >= 0 && y >= 0 && x < width && y < height;
    Controls c;
    const auto bound = [&](int vk) { return modern.on && held(vk); };
    c.left = held(0x25) || bound(modern.left) || (inside && x < 5);
    c.up = held(0x26) || bound(modern.up) || (inside && y < 5);
    c.right = held(0x27) || bound(modern.right) || (inside && x >= width - 5);
    c.down = held(0x28) || bound(modern.down) || (inside && y >= height - 5);
    c.turn_left = held(0x2E);   // Del
    c.turn_right = held(0x22);  // Page Down
    c.zoom_in = held(0x2D);     // Insert
    c.zoom_out = held(0x21);    // Page Up
    c.tilt_up = held(0x24);     // Home
    c.tilt_down = held(0x23);   // End
    return c;
}

CameraRules parse_camera_rules(const std::vector<uint8_t>& adjust_ini) {
    const std::map<std::string, std::string> v = ini_values(adjust_ini);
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

// A base the world no longer has is gone from the view, the map display and the commands.
void Mission::sync_bases() {
    if (!world_) return;
    for (int i = 0; i < kPlayers; ++i)
        if (!world_->base(i).standing) bases_.at(i).state = 0;
}

Mission::Animated Mission::load_animated(const PakSet& paks, const std::string& model, const std::string& animation,
                                         float scale, int level) const {
    const Model mesh = load_drawn_model(paks, model + ".msh", "txt/", names_);
    const Animation moves = parse_animation(paks.read(animation));
    if (mesh.materials.empty() || moves.frames.empty()) throw std::runtime_error(model + ": nothing to draw");

    Animated out;
    for (const Material& material : mesh.materials) {
        const Image image = decode_3df(paks.read(material.texture + ".3df"));
        out.batches.push_back(make_batch(renderer_, darkened(image, level), true));
        // "ani_0" names a sequence, its texture is the first picture (sidecar_materials), the others count on.
        if (lower(material.name).rfind("ani", 0) != 0 || material.texture.back() != '0') continue;
        const std::string stem = material.texture.substr(0, material.texture.size() - 1);
        std::vector<Scene::Batch> pictures{out.batches.back()};
        for (int k = 1; paks.contains(stem + std::to_string(k) + ".3df"); ++k)
            pictures.push_back(
                make_batch(renderer_, darkened(decode_3df(paks.read(stem + std::to_string(k) + ".3df")), level), true));
        out.sequences.emplace_back(out.batches.size() - 1, std::move(pictures));
    }

    // Where a weapon sits: on the first of the highest vertices of the .msh.
    const MeshObject* highest = nullptr;
    size_t summit = 0;
    for (const MeshObject& part : mesh.objects)
        for (size_t i = 0; i < part.vertices.size(); ++i)
            if (!highest || part.vertices[i].z > highest->vertices[summit].z) highest = &part, summit = i;

    out.owner.resize(mesh.materials.size());
    for (const auto& frame : moves.frames) {
        std::vector<std::vector<Scene::Point>> skins(mesh.materials.size());
        float lowest = 0, top = 0;
        bool first = true;
        for (const MeshObject& part : mesh.objects) {
            const int object = static_cast<int>(&part - mesh.objects.data());
            const auto name = std::find(moves.objects.begin(), moves.objects.end(), part.name);
            if (name == moves.objects.end()) continue;
            const std::array<float, 12>& m = frame[name - moves.objects.begin()];
            const auto moved = [&](const MeshVertex& v) {
                const std::array<float, 3> at = frame_vertex(part, m, v);
                return std::array<float, 3>{at[0] * scale, at[1] * scale, at[2] * scale};
            };
            if (&part == highest) top = moved(part.vertices[summit])[2];
            for (const Face& face : part.faces) {
                if (face.material >= skins.size()) throw std::runtime_error(model + ": face of an unknown material");
                if (out.frames.empty()) out.owner[face.material].push_back(object), out.last = face.material;
                for (const uint16_t index : face.vertex) {
                    const MeshVertex& v = part.vertices.at(index);
                    const std::array<float, 3> at = moved(v);
                    // The original draws these with x and y swapped and stands them on their lowest point.
                    lowest = first ? at[2] : std::min(lowest, at[2]);
                    first = false;
                    skins[face.material].push_back({at[1], at[0], at[2], v.u, v.v});
                }
            }
        }
        // Every frame stands on the height it is drawn at.
        for (std::vector<Scene::Point>& points : skins)
            for (Scene::Point& p : points) p.z -= lowest;
        out.frames.push_back(std::move(skins));
        out.top.push_back(top - lowest);
        out.lowest.push_back(lowest);
    }
    return out;
}

Mission::Part Mission::load_part(const PakSet& paks, const std::vector<uint8_t>& reflux,
                                 const std::string& section) const {
    const std::map<std::string, std::string> values = ini_values(reflux, section);
    const auto number = [&](const char* key, float fallback) {
        const auto found = values.find(key);
        return found == values.end() ? fallback : real_number(found->second, "reflux.ini [" + section + "]: " + key);
    };
    const auto file = values.find("PartFile");
    if (file == values.end()) throw std::runtime_error("reflux.ini [" + section + "]: no PartFile");
    const std::string model = "robots/" + file->second;
    // The defaults of the original.
    Part part = load_part(paks, model, model + ".msa", number("LoadScale", 0.6f));
    part.pivot_z = -number("PivotZ", 0);  // z points down in the original (rr_soft.exe 0x43f6f0)
    part.loop_begin = whole_part(number("ShopLoopBegin", 1), "reflux.ini: ShopLoopBegin");
    part.loop_end = whole_part(number("ShopLoopEnd", 30), "reflux.ini: ShopLoopEnd");
    return part;
}

Mission::Part Mission::load_part(const PakSet& paks, const std::string& model, const std::string& animation,
                                 float scale) const {
    Part part;
    part.model = load_animated(paks, model, animation, scale, 15);
    for (const Material& material : load_drawn_model(paks, model + ".msh", "txt/", names_).materials) {
        const Image image = decode_3df(paks.read(material.texture + ".3df"));
        for (const int level : {1, 2, 3, 12, 13, 14, 15})
            part.glows[level].push_back(make_batch(renderer_, darkened(image, level)));
    }
    return part;
}

Mission::Mission(const PakSet& paks, int side, int level, Renderer& renderer, const Purchases& bought,
                 int* since_warning, const std::string& view)
    : renderer_(renderer), names_(material_table(paks)), owned_(bought.boosters) {
    if (since_warning) since_warning_ = since_warning;
    const bool storm_drain = level == kStormDrainLevel && side == kStormDrainSide && view.empty();
    const std::string letter = side == 0 ? "a" : "b";
    const std::string name = !view.empty() ? view
                             : level == 0  ? "credits"
                                           : letter + (level < 10 ? "-0" : "-") + std::to_string(level);
    const std::map<std::string, std::string> v = ini_values(paks.read("adjust.ini"));
    rules_ = parse_camera_rules(paks.read("adjust.ini"));

    const Map map = storm_drain ? storm_drain_map() : load_map(paks, name);
    width_ = map.field.width;
    height_ = map.field.height;
    bases_ = storm_drain ? storm_drain_bases() : parse_lgd(paks.read("maps/" + name + "/" + name + ".lgd"));
    scene_ = load_scene(paks, map, renderer, true);
    speakers_ = load_speakers(paks, map);
    if (side < 0 || side >= kBases) throw std::runtime_error(name + ": no such side");
    if (level == 16) {
        // On either side (rr_soft.exe 0x40c350). 0x4725b0: the cells of the first texture are no part of the map, and
        // the rows from 63 on are not shown before the first gates open (0x40cbd0).
        cut_ = true;
        for (const Cell& cell : map.field.cells) scene_.hidden.push_back(cell.texture == 0);
        scene_.cut_row = kCutRow;
    }

    ring_x_ = value(v, "main_base_displacement_x");
    ring_y_ = value(v, "main_base_displacement_y");
    ring_z_ = value(v, "main_base_level");
    diamond_z_ = value(v, "cukierek_level");
    diamond_speed_ = value(v, "cukierek_rotate_speed");
    // The original takes the top twelve bits of the colour alpha << 24 | white, with their sign, as the light level.
    const uint32_t alpha = static_cast<uint32_t>(whole_part(value(v, "base_alpha"), "adjust.ini: base_alpha"));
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

    if (view.empty()) {
        world_.emplace(paks, side, level, bought);
        // Missions 5 and 6 start with stages already gone: nothing blows up and nothing is told for them.
        for (int i = 0; i < kPlayers; ++i) shown_stages_[i] = world_->base(i).stages;
        sync_bases();
        light_mult_ = value(v, "robot_static_light_mult");
        ambient_ = value(v, "robot_ambient");
        car_light_ = {value(v, "taran_light_radius"), value(v, "taran_static_light_mult"),
                      static_cast<uint32_t>(whole_part(value(v, "taran_ambient"), "adjust.ini: taran_ambient"))};
        flame_ = load_animated(paks, "effect/jetflame", "effect/jetflame.msa", 1.0f, 15);
        // Heights of the original count downwards.
        flame_level_ = value(v, "jetpack_flame_level");
        flame_from_ = -value(v, "jetpack_min_flame_level");
        // The textures of all parts the mission can show are loaded now, not in the middle of a frame.
        const std::vector<uint8_t> reflux = paks.read("reflux.ini");
        std::set<int> weapons, legs;
        for (const Robot& robot : world_->robots()) weapons.insert(robot.weapon), legs.insert(robot.legs);
        (side == 0 ? red_star_parts : terraflux_parts)(level, weapons, legs);
        for (int i = 0; i < kParts; ++i) {
            if (world_->offers_weapon(i)) weapons.insert(i);
            if (world_->offers_legs(i)) legs.insert(i);
        }
        if (level == 16) weapons.insert(kAlienHead), legs.insert(kAlienLegs);
        if (level == 0) weapons.insert({1, 8, 9, 10, 14, 15}), legs.insert({1, 8});
        for (const int i : weapons) weapons_.emplace(i, load_part(paks, reflux, "Head" + std::to_string(i)));
        for (const int i : legs) legs_.emplace(i, load_part(paks, reflux, "Legs" + std::to_string(i)));
        // The projectile of an infector leaves infector_level under the top of the weapon (0x446ec0), whose height over
        // the robot the legs make; the unfolded cube has it at its own height (0x43f7c7).
        if (const auto found = weapons_.find(kInfector); found != weapons_.end()) {
            const Animated& head = found->second.model;
            const float over = head.top[0] + head.lowest[0] - kInfectorLevel;
            for (const auto& [i, part] : legs_)
                world_->set_muzzle(
                    i, over + (i == kCubeLegs ? 0 : part.model.top[0] + part.pivot_z + found->second.pivot_z));
        }
        // rr_soft.exe 0x477d60: the unfolding cube, at the LoadScale of its chassis.
        if (legs.count(kCubeLegs)) cube_ = load_part(paks, "robots/cube", "robots/cube_ex.msa", 0.78f);
        load_commands(paks);
        load_shop(paks);
        load_effects(paks);
        // rr_soft.exe 0x4ee044: the rail cars of mission 13, the first picture of their animation.
        if (!world_->cars().empty()) car_ = load_part(paks, "effect/taran", "effect/taran.msa", 1.0f);
        // enable_snow, set by the setups of Red Star 14 (rr_soft.exe 0x4ffef0) and Terraflux 10 (0x50ac70).
        if (level == (side == 0 ? 14 : 10)) snow_.emplace(paks.read("adjust.ini"), game_view(0, 0, 1));
        // enable_rain, set by the setups of Red Star 5 (rr_soft.exe 0x4f8910) and Terraflux 8 (0x508cc0).
        if (storm_drain || level == (side == 0 ? 5 : 8))
            rain_.emplace(paks.read("adjust.ini"), game_view(0, 0, 1), world_->fans());
        // rr_soft.exe 0x40dfxx loads the mesh at switch_load_scale, 0x4eb760 reads the rest.
        switch_glow_ = load_part(paks, "effect/sw-glow", "effect/sw-glow.msa", value(v, "switch_load_scale"));
        switch_ = {value(v, "switch_dx"), value(v, "switch_dy"), value(v, "switch_glow_level"),
                   value(v, "switch_angle"), value(v, "switch_glow_range")};
        if (level == 16) {  // one setup for both sides (0x5166b0); rr_soft.exe 0x40e9c0, 0x516360, 0x48f440
            constexpr const char* kPieces = "drmlu";
            for (int i = 0; i < 5; ++i) {
                const std::string mesh = std::string("effect/alien-") + kPieces[i];
                alien_glows_.push_back(load_part(paks, mesh, mesh + ".msa", 1.0f));
                const std::string key = "alien_switch_" + std::to_string(i + 1);
                alien_places_[i] = {value(v, (key + "_dx").c_str()), value(v, (key + "_dy").c_str())};
            }
            beam_ = load_animated(paks, "effect/pipe", "effect/pipe.msa", value(v, "pipe_load_scale"), 15);
            for (Scene::Batch& batch : beam_.batches) batch.oring = true;
            beam_stretch_ = value(v, "pipe_len");
            beam_shift_ = value(v, "pipe_shift2");
            beam_levels_ = {value(v, "alien_ff1_level"), value(v, "alien_ff2_level"), value(v, "alien_ff3_level")};
        }
        // The original loads the ring at a tenth and draws it with the texture it has bound, the third one (0x49ec50).
        wave_ = load_animated(paks, "effect/disturb", "effect/disturb.msa", 0.1f, 15);
        const Image ring = decode_3df(paks.read("txt/disturb3.3df"));
        for (int i = 1; i < 16; ++i) wave_glows_[i] = make_batch(renderer_, darkened(ring, i));
        // A mission may take stages of a base before it starts.
        for (int i = 0; i < kPlayers; ++i) shown_stages_[i] = world_->base(i).stages;
    }

    // Above the own base, turned as adjust.ini says: not as the first camera of the .seq, which the preview uses.
    // Without a base (Red Star 12) the .lgd still names the place (rr_soft.exe 0x411ad0).
    const Base& own = bases_[side];
    to_ = {rules_.camera_rot_angle, rules_.camera_view_angle, own.x, own.y, rules_.camera_z};
    const int half_width = width_ / 2, half_height = height_ / 2;  // whole cells
    from_ = {kFlightHeading, kFlightPitch, static_cast<float>(half_width) * kCell,
             static_cast<float>(half_height) * kCell, rules_.camera_z * 1.5f};
    camera_ = from_;
}

void Mission::set_size(int width, int height) {
    picture_width_ = width;
    picture_height_ = height;
    if (snow_) snow_->set_view(map_view(0, 0, 1));
    if (rain_) rain_->set_view(map_view(0, 0, 1));
}

void Mission::zoom(float notches) {
    // Four notches from the nearest to the farthest at the speed of adjust.ini.
    camera_.z = std::clamp(camera_.z + notches * 5 * rules_.zoom_speed, -rules_.min_zoom, -rules_.max_zoom);
}

void Mission::orbit(float turn, float tilt) {
    camera_.heading = heading_of(camera_.heading + turn);
    // steer() keeps the pitch in whole steps, so what is less waits.
    tilt_due_ += tilt;
    const float whole = std::trunc(tilt_due_);
    tilt_due_ -= whole;
    camera_.pitch = std::clamp(camera_.pitch + whole, kLowestPitch, kHighestPitch);
}

void Mission::look(const Camera& camera) {
    camera_ = camera;
    flight_ = 1;
}

void Mission::frame(const Controls& controls) {
    if (over()) building_ = pressed_ = dragging_ = paused_ = help_ = false;
    if (!paused_) ++frames_;
    // The camera and the robots move under a frame that is held still.
    if (dragging_ && world_) drag(*world_, pointer_x_, pointer_y_);
    if (building_ && !paused_) {
        ++spin_;
        const int under = part_under(pointer_x_ - inset_x(), pointer_y_ - inset_y());
        if (under != part_) part_ = under, part_since_ = frames_;
    }
    // 5 ticks in 8 frames.
    if (world_ && !paused_) {
        const size_t before = world_->robots().size();
        for (ticks_due_ += 5; ticks_due_ >= 8; ticks_due_ -= 8) {
            world_->tick();
            march(*world_);
            announce(*world_);
            advance_effects();
            advance_sounds();
            sync_bases();
        }
        advance_hud(*world_, before);
        shake_camera();
        const std::optional<size_t> under =
            building_ || pointer_x_ < 0 ? std::nullopt : robot_at(*world_, pointer_x_, pointer_y_);
        if (under != hover_) hover_ = under, hover_since_ = frames_;
    }
    if (!flying()) {
        if (!building_) steer(camera_, controls, rules_, width_, height_);
        if (cut_) cut_map();
        return;
    }
    flight_ = std::min(flight_ + rules_.camera_move_speed, 1.0f);
    const float t = std::sin(flight_ * 1.5707963f);
    const auto between = [t](float from, float to) { return from + (to - from) * t; };
    // The short way round.
    const float turn = std::remainder(to_.heading - from_.heading, 256.0f);
    camera_ = {heading_of(from_.heading + turn * t), std::nearbyint(between(from_.pitch, to_.pitch)),
               between(from_.x, to_.x), between(from_.y, to_.y), between(from_.z, to_.z)};
}

// rr_soft.exe 0x513ce0 and 0x4766a0 open the map, 0x476760 fades the last rows in over 256 pictures, 0x409d10 holds
// the camera: within the columns of the map in its row, and short of the last rows of it.
void Mission::cut_map() {
    if (opened_ < 0 && world_ && world_->map_opened()) {
        opened_ = 0;
        scene_.cut_row = height_;
        renderer_.update_texture(map_texture_, minimap_image());
        scene_.cut_row = kCutRow;
    }
    if (opened_ >= 0 && opened_ < 256) scene_.cut_share = static_cast<float>(++opened_) / 256;
    const int column = static_cast<int>(camera_.x / kCell);
    const int row = std::clamp(static_cast<int>(camera_.y / kCell), 0, height_ - 1);
    const bool further = opened_ >= 0 && column >= 22 && column <= 55;
    camera_.y = std::min(camera_.y, (further ? 83 : 59) * kCell);
    int first = 0, last = width_ - 4;
    const auto shown = [&](int x) { return !scene_.hidden[static_cast<size_t>(row) * width_ + x]; };
    while (first < width_ - 1 && !shown(first)) ++first;
    while (last > 0 && !shown(last)) --last;
    camera_.x = std::min(std::max(camera_.x, first * kCell), std::max(last, 0) * kCell);
}

void Mission::put(Animated& model, int frame, float x, float y, float z, float turn, uint32_t light, bool glow,
                  const Camera& camera, const View& view, const Sides* sides, std::vector<Scene::Batch>* skin,
                  float size) {
    const float c = std::cos(turn), s = std::sin(turn);
    const auto& skins = model.frames[frame % model.frames.size()];
    const float lowest = model.lowest[frame % model.frames.size()];
    std::vector<Scene::Batch>& batches = skin ? *skin : model.batches;
    const std::array<float, 3> eye = ray_through(camera, view, 0, 0).from;
    for (size_t i = 0; i < batches.size(); ++i) {
        Scene::Batch& batch = batches[i];
        batch.points = skins[i];
        for (Scene::Point& p : batch.points) {
            const float px = p.x * size, py = p.y * size;
            p.x = x + px * c - py * s;
            p.y = y + px * s + py * c;
            // Shrunk about the origin of the model, which stays where it was (rr_soft.exe 0x42bf50).
            p.z = z + (p.z + lowest) * size - lowest;
            p.light = light;
        }
        if (sides) shade(batch.points, *sides);
        if (skin) cull(batch.points, {eye[0] - x, eye[1] - y, eye[2] - z});
        if (!glow) light_up(batch.points, lamps_, {x, y, z});
        draw_batch(batch, camera, view, glow, renderer_);
    }
}

// The light of the ground below the robot, dimmed and lifted as adjust.ini says: one colour for the whole robot. It
// takes the floor light of shots, spotlights and switches with it, and only robots do (rr_soft.exe 0x43cd85). What
// shoots and explodes also lights it by the side of a face (effects.cpp).
uint32_t Mission::robot_light(float x, float y) const {
    return light_at(x, y, light_mult_, ambient_, floor_);
}

uint32_t Mission::light_at(float x, float y, float mult, float add, const std::vector<Flash>& flashes) const {
    const float cx = std::min(std::max(x / kCell, 0.0f), width_ - 0.001f);
    const float cy = std::min(std::max(y / kCell, 0.0f), height_ - 0.001f);
    const int column = static_cast<int>(cx), row = static_cast<int>(cy);
    const float fx = cx - column, fy = cy - row;
    const uint32_t* upper = &scene_.light.at(static_cast<size_t>(row) * (width_ + 1) + column);
    const uint32_t* lower = upper + width_ + 1;
    // The flashes lie on the corners as the light of the ground does.
    const float left = column * kCell, up = row * kCell;
    const auto spotted = [&](uint32_t light, float at_x, float at_y) {
        return flashed(light, at_x, at_y, width_, height_, flashes);
    };
    const uint32_t corner[4] = {spotted(upper[0], left, up), spotted(upper[1], left + kCell, up),
                                spotted(lower[0], left, up + kCell), spotted(lower[1], left + kCell, up + kCell)};
    uint32_t light = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const auto channel = [shift](uint32_t colour) { return static_cast<float>(colour >> shift & 255); };
        const float top = channel(corner[0]) * (1 - fx) + channel(corner[1]) * fx;
        const float bottom = channel(corner[2]) * (1 - fx) + channel(corner[3]) * fx;
        const float lit = (top * (1 - fy) + bottom * fy) * mult + add;
        light |= static_cast<uint32_t>(std::min(lit, 255.0f)) << shift;
    }
    return light;
}

// A half frame counts as begun. From the end of the loop of reflux.ini on it repeats; it stays where the walk ended.
std::pair<int, float> Mission::pose(const Robot& robot) const {
    // The weapon of a cube sits at the height of the robot itself (rr_soft.exe 0x43f7c7).
    if (robot.legs == kCubeLegs) return {robot.hop, stand(robot)};
    const Part& legs = legs_.at(robot.legs);
    // The rotor of the propeller turns whether it flies or not (0x44daa0).
    const int step = robot.legs == kPropellerLegs && world_ ? world_->ticks() : (robot.stride + 1) / 2;
    const int length = std::max(1, legs.loop_end - legs.loop_begin);
    // A jet pack sways all the time, a picture a tick, the first 60 of its 61 (0x44e530, 0x44e81c).
    const int frame = robot.legs == kJetPack && world_ ? std::max(0, world_->ticks() - robot.born) % 60
                      : step < legs.loop_end           ? step
                                                       : legs.loop_begin + (step - legs.loop_begin) % length;
    return {frame, stand(robot) + legs.model.top[frame % legs.model.top.size()] + weapons_.at(robot.weapon).pivot_z +
                       legs.pivot_z};
}

// rr_soft.exe 0x43d946: while a cube is not folded it is drawn as cube.msh, its animation run backwards.
std::pair<Mission::Part*, int> Mission::legs_of(const Robot& robot) {
    if (robot.legs == kCubeLegs && robot.morph < kFolded) return {&cube_, kFolded - 1 - robot.morph};
    return {&legs_.at(robot.legs), pose(robot).first};
}

// The original keeps its robots 10 over the ground, down into water and acid (0x4498f0, traced on the oracle).
float Mission::stand(float x, float y) const {
    if (world_ && world_->iced(x, y)) return 10;
    return height_at(x, y) + 10;
}

// Over water a hovercraft rides 30 above it (0x44dde0), and legs of an amphibian that would be 90 or more deep swim
// there, rising and falling (0x44c400). The rules of the game do not look at either.
// ponytail: the hovercraft is up at once, the original lifts it 5 a tick.
float Mission::stand(const Robot& robot) const {
    if (robot.lift != 0) return stand(robot.x, robot.y) + robot.lift;  // thrown by the magnetic head
    if (flies(robot.legs)) return robot.hover;
    const float z = stand(robot.x, robot.y);
    if (!world_) return z;
    const Grid& grid = world_->grid();
    const Tile at{static_cast<int>(robot.x / 200), static_cast<int>(robot.y / 200)};
    if (z > 0 || !grid.inside(at) || (grid.at(at) & kWater) == 0) return z;
    if (robot.legs == 13) return 30;
    if (robot.legs == 5) return std::max(z, -90 - (1 + std::sin(2.0f * world_->ticks())) * 10);
    return z;
}

Mission::Stance Mission::stance(const World& world, const Robot& robot) {
    const auto [legs, frame] = legs_of(robot);
    // rr_soft.exe 0x444700: a shot runs the animation of the head once, a picture a tick.
    const int since = world.ticks() - robot.shot_at + 1;
    const int swing = since < static_cast<int>(weapons_.at(robot.weapon).model.frames.size()) ? since : 0;
    const float turn = (robot.heading + 128) * kTurn;
    const float size = robot.legs == kCubeLegs ? 1 - static_cast<float>(robot.morph) / kFolded : 1;
    return {robot.x, robot.y, stand(robot), pose(robot).second, turn, turn + robot.turret * kTurn, size,
            legs,    frame,   swing};
}

// rr_soft.exe 0x4ee2f0: effect/taran at taran_level over the level ground, lit like the robots. The model does not sit
// on the point that runs over: the loader gives it an offset of 300 (0x4ecf10, +0x730), turned with the car; that it is
// sideways, and the 95 along it, are measured on the picture of the original at a known position of a car.
// No shadow: rr_soft.exe draws a square with one (0x4eeb10), but its texture misses the car (docs/exploration.md).
void Mission::draw_cars(const World& world, const View& view) {
    constexpr float kAside = -300, kAlong = 95;
    for (const Car& car : world.cars()) {
        const float turn = car.heading * kTurn, c = std::cos(turn), s = std::sin(turn);
        const float x = car.x + c * kAside - s * kAlong, y = car.y + s * kAside + c * kAlong;
        // Its light (Taran::draw 0x4ee2f0): the ground's taran_light_radius to its four sides times
        // taran_static_light_mult, from below their mean, from above nothing, and no channel under taran_ambient.
        const float reach = car_light_.radius;
        Sides sides{};
        const std::array<std::array<float, 2>, 4> spots{{{reach, 0}, {-reach, 0}, {0, reach}, {0, -reach}}};
        for (size_t i = 0; i < spots.size(); ++i)
            sides[i] = light_at(car.x + spots[i][0], car.y + spots[i][1], car_light_.mult, 0);
        for (int shift = 0; shift < 24; shift += 8) {
            uint32_t sum = 0;
            for (int i = 0; i < 4; ++i) sum += sides[i] >> shift & 255;
            sides[5] |= sum / 4 << shift;
        }
        for (uint32_t& side : sides)
            for (int shift = 0; shift < 24; shift += 8)
                if ((side >> shift & 255) < car_light_.least)
                    side = (side & ~(255u << shift)) | car_light_.least << shift;
        put(car_.model, 0, x, y, 30, turn, 0, false, camera_, view, &sides);
    }
}

// The legs, and the weapon on their highest vertex. Their shadow is draw_shadows(). The weapon of a cube grows
// out of it as it unfolds (rr_soft.exe 0x43dde0).
void Mission::draw_robots(const World& world, const View& view) {
    for (size_t i = 0; i < world.robots().size(); ++i) {
        const Robot& robot = world.robots()[i];
        if (robot.dead) continue;
        const Stance now = stance(world, robot);
        const auto [x, y, z, height, turn, aim, size, legs, frame, swing] = now;
        Part& weapon = weapons_.at(robot.weapon);
        // rr_soft.exe 0x43cc10: in ice all of it shows effect/ice at half light (frozen_robot_intensity).
        if (robot.frozen > 0) {
            std::vector<Scene::Batch> on_legs(legs->model.batches.size(), frost_.batch);
            std::vector<Scene::Batch> on_weapon(weapon.model.batches.size(), frost_.batch);
            put(legs->model, frame, x, y, z, turn, 0x808080, false, camera_, view, nullptr, &on_legs);
            if (size > 0)
                put(weapon.model, swing, x, y, height, aim, 0x808080, false, camera_, view, nullptr, &on_weapon, size);
            continue;
        }
        // rr_soft.exe 0x43d853: for its first 768 ms a built robot is a glow, ORed into the picture at one of the 16
        // palette levels. It fades in; then the texture of the last face of its weapon comes over all of it; then that
        // alone fades out. The original counts steps of 8 ms.
        // ponytail: counted in game ticks of 27 ms, not in pictures. The robots of the .ir get none.
        const int age = (world.ticks() - robot.born) * 80 / 3 / 8;
        if (robot.born > 0 && age < 96) {
            // The top bits of a colour of this alpha, see shade in the constructor.
            const auto level = [](int alpha) { return alpha >> 5 | (alpha >> 4 & 8); };
            const int own = age < 32 ? level(age * 8) : age < 64 ? 15 : 0;
            const int over = age < 32 ? 0 : level(age < 64 ? (age - 32) * 8 : 760 - age * 8);
            const auto glow = [&](Animated& model, int picture, float up, float heading,
                                  std::vector<Scene::Batch>& skin, float scale = 1) {
                put(model, picture, robot.x, robot.y, up, heading, 0, true, camera_, view, nullptr, &skin, scale);
            };
            if (own) {
                glow(legs->model, frame, z, turn, legs->glows[own]);
                if (size > 0) glow(weapon.model, 0, height, aim, weapon.glows[own], size);
            }
            if (over) {
                const Scene::Batch& last = weapon.glows[over][weapon.model.last];
                std::vector<Scene::Batch> on_legs(legs->model.batches.size(), last);
                std::vector<Scene::Batch> on_weapon(weapon.model.batches.size(), last);
                glow(legs->model, frame, z, turn, on_legs);
                if (size > 0) glow(weapon.model, 0, height, aim, on_weapon, size);
            }
            continue;
        }
        uint32_t light = robot_light(robot.x, robot.y);
        // adjust.ini: shieldHightlight 128,64,0 on a robot with the defense bonus.
        if (robot.has(kDefenseBonus))
            light = std::min(255u, (light >> 16 & 255) + 128) << 16 | std::min(255u, (light >> 8 & 255) + 64) << 8 |
                    (light & 255);
        // rr_soft.exe 0x43cc7b: the tracks of the caterpillar run while it takes a step, a picture every four frames.
        // Only its materials name a sequence.
        legs->model.show(robot.stepping ? frames_ / 4 : 0);
        put(legs->model, frame, robot.x, robot.y, z, turn, light, false, camera_, view);
        legs->model.show(0);  // the shop and the parts of a destroyed robot take the first picture
        if (size > 0)
            put(weapon.model, swing, robot.x, robot.y, height, aim, light, false, camera_, view, nullptr, nullptr,
                size);
        // rr_soft.exe 0x43e7c0: a robot with the speed bonus shows where it was 3 and 5 ticks ago, ORed into the
        // picture at alpha 128 and 64 (adjust.ini: robot_blur_len 2, _delay 2, _alpha 128), palette levels 12 and 2.
        // One that has not moved by more than 5 since shows nothing.
        if (!robot.has(kSpeedBonus) || i >= past_.size()) continue;
        for (const auto& [ticks, level] : {std::pair<size_t, int>{3, 12}, {5, 2}}) {
            if (ticks >= past_[i].size()) break;
            const Stance& was = past_[i][ticks];
            if (std::fabs(was.x - x) <= 5 && std::fabs(was.y - y) <= 5 && std::fabs(was.z - z) <= 5) continue;
            put(was.legs->model, was.frame, was.x, was.y, was.z, was.turn, 0, true, camera_, view, nullptr,
                &was.legs->glows[level]);
            if (was.size > 0)
                put(weapon.model, was.swing, was.x, was.y, was.height, was.aim, 0, true, camera_, view, nullptr,
                    &weapon.glows[level], was.size);
        }
    }
    // rr_soft.exe 0x44e7d0: the flame below a jet pack in the air, a picture of its sequence every frame. It does not
    // turn with the robot, both its squares show from every side (oracle). The jet car and all other legs have none.
    flame_.show(frames_);
    for (const Robot& robot : world.robots()) {
        if (robot.dead || robot.legs != kJetPack || robot.hover <= flame_from_) continue;
        const Animated& legs = legs_.at(kJetPack).model;
        const float z = robot.hover - legs.lowest[pose(robot).first % legs.lowest.size()] - flame_level_;
        put(flame_, 0, robot.x, robot.y, z, 0, 0xFFFFFF, true, camera_, view, nullptr);
    }
}

void Mission::draw(float x, float y, float scale) {
    if (building_) {
        const re::Fit shop = shop_place({scale, x, y});
        return draw_shop(shop.x, shop.y, scale);
    }
    const View view = map_view(x, y, scale);
    // The waves go by the picture, the obstacles by the tick of the game (5 in 8 pictures), as in the original.
    std::vector<Posed> doors;
    if (world_)
        for (const Gate& gate : world_->gates()) doors.push_back({gate.at.x, gate.at.y, gate.frame});
    // The fans of mission A5 turn as long as they blow.
    if (world_)
        for (const Tile fan : world_->fans()) doors.push_back({fan.x, fan.y, world_->fan_frame()});
    std::vector<size_t> iced;
    if (world_ && world_->icy()) {
        const std::vector<uint32_t>& flags = world_->grid().flags;
        for (size_t i = 0; i < flags.size(); ++i)
            if (flags[i] & kIced) iced.push_back(i);
    }
    animate(scene_, frames_, frames_ * 5 / 8, doors, iced);
    floor_ = flashes();
    std::vector<Lamp> side = wave_lamps(), spot_side;
    spot_lights(scene_, frames_, floor_, spot_side);
    light_switches(floor_, spot_side);
    side.insert(side.end(), spot_side.begin(), spot_side.end());
    renderer_.set_filtering(options_.filter);
    if (ground_) draw_scene(scene_, camera_, view, renderer_, floor_, side);
    draw_mark(view);
    lamps_ = lamps();
    lamps_.insert(lamps_.end(), spot_side.begin(), spot_side.end());
    draw_puddles(view);
    if (world_ && options_.shadows) draw_shadows(*world_, view);
    if (world_) draw_robots(*world_, view);
    if (world_) draw_cars(*world_, view);
    for (const Prop& prop : props_) {
        Scene::Batch lit = prop.batch;
        light_up(lit.points, lamps_, prop.at);
        draw_batch(lit, camera_, view, false, renderer_);
    }
    for (int i = 0; i < kBases; ++i) {
        const Base& base = bases_[i];
        if (base.state == 0) continue;
        // As many rings as the base has stages left, red first; the code of missions 5 and 6 takes some at the start.
        const int rings = world_ ? world_->base(i).stages : base.rings;
        if (base.state == 3)
            for (int k = 0; k < std::min<int>(rings, static_cast<int>(rings_.size())); ++k)
                put(rings_[k], frames_ % kRingFrames, base.x + ring_x_, base.y + ring_y_, -(base.z + ring_z_), 0,
                    0xFFFFFF, true, camera_, view);
        // The heights of the original count downwards.
        const float turn = heading_of(frames_ * diamond_speed_) * kTurn;
        put(diamonds_[i], frames_, base.x, base.y, -diamond_z_, turn, 0xFFFFFF, true, camera_, view);
    }
    draw_waves(view);
    draw_switches(view);
    draw_shield(view);
    draw_dust(view);
    draw_effects(view);
    renderer_.set_filtering(false);
    lamps_.clear();
    if (hud_) {
        draw_selection(x, y, scale);
        draw_minimap(x, y, scale);
        draw_hud(x, y, scale);
        draw_tooltip(x, y, scale);
    }
    draw_overlay(x, y, scale);
    if (hud_) {
        // The tip and the end of a mission stay bright over help and pause.
        if (world_ && hint_ != 0 && !over()) draw_tip(x, y, scale, hint_);
        draw_end(x, y, scale);
    }
    const float left = x + 2 * scale, top = y + 2 * scale;
    const float right = x + static_cast<float>(picture_width_ - 3) * scale;
    const float bottom = y + static_cast<float>(picture_height_ - 3) * scale;
    constexpr float kFar = 4096;
    renderer_.draw_quad(black_, left - kFar, top - kFar, kFar, 2 * kFar);
    renderer_.draw_quad(black_, right, top - kFar, kFar, 2 * kFar);
    renderer_.draw_quad(black_, left, top - kFar, right - left, kFar);
    renderer_.draw_quad(black_, left, bottom, right - left, kFar);
    draw_pointer(x, y, scale);
}

}  // namespace rr
