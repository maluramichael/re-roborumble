#include "game/preview.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>
#include <stdexcept>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/texture.h"

namespace rr {
namespace {

constexpr float kCell = 200;
// One step down of the ground and of an object's flags.
constexpr float kLevel = 75;
// Focal lengths in pixels of the window: the vertical one is 15/16 of the horizontal one.
constexpr float kFocalX = 180, kFocalY = 168.75f;
constexpr float kTurn = 6.2831853f / 256;

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
    return text;
}

// One batch per texture file; a file that is missing draws black.
class Textures {
public:
    Textures(Scene& scene, const PakSet& paks, Renderer& renderer) : scene_(scene), paks_(paks), renderer_(renderer) {}

    std::vector<Scene::Point>& points(const std::string& file) {
        auto found = batches_.find(file);
        if (found == batches_.end()) {
            const Image image = paks_.contains(file) ? decode_3df(paks_.read(file)) : Image{1, 1, {0xFF000000u}};
            found = batches_.emplace(file, scene_.batches.size()).first;
            scene_.batches.push_back({renderer_.add_texture(image), {}});
        }
        return scene_.batches[found->second].points;
    }

private:
    Scene& scene_;
    const PakSet& paks_;
    Renderer& renderer_;
    std::map<std::string, size_t> batches_;
};

// The corners of a cell are those of the cells around it: one height per point of the grid.
void add_cell(std::vector<Scene::Point>& out, const Ground& ground, int x, int y) {
    const auto corner = [&](int dx, int dy) {
        const int cx = x + dx, cy = y + dy;
        float z = 0;
        if (cx < ground.width && cy < ground.height && !ground.levels.empty())
            z = -kLevel * ground.levels[static_cast<size_t>(cy) * ground.width + cx];
        return Scene::Point{cx * kCell, cy * kCell, z, static_cast<float>(dx), static_cast<float>(dy)};
    };
    const Scene::Point a = corner(0, 0), b = corner(1, 0), c = corner(1, 1), d = corner(0, 1);
    out.insert(out.end(), {a, b, c, a, c, d});
}

// How a model is put on its cells: the part of it that stands on the ground is stretched over the cells of its class;
// a class without a size takes the model as it is and its size from the BOX markers.
struct Footprint {
    float x = 0, y = 0, scale_x = 1, scale_y = 1, scale_z = 1;
    int width = 0, depth = 0;  // in cells
};

// The parts of an animated model at the first frame of its .msa: turned about their pivot and put where the frame says.
void rest(Model& model, const Animation& animation) {
    if (animation.frames.empty()) return;
    for (size_t i = 0; i < animation.objects.size(); ++i) {
        const std::array<float, 12>& m = animation.frames.front()[i];
        for (MeshObject& object : model.objects) {
            if (object.name != animation.objects[i]) continue;
            for (MeshVertex& v : object.vertices) {
                const float x = v.x - object.point[0], y = v.y - object.point[1], z = v.z - object.point[2];
                v.x = x * m[0] + y * m[3] + z * m[6] + m[9];
                v.y = x * m[1] + y * m[4] + z * m[7] + m[10];
                v.z = x * m[2] + y * m[5] + z * m[8] + m[11];
            }
        }
    }
}

bool marker(const MeshObject& object) {
    return lower(object.name).find("box") != std::string::npos;
}

Footprint footprint(const Model& model, int width, int depth) {
    const bool stretch = width > 0 && depth > 0;
    float low_x = 1e9f, low_y = 1e9f, high_x = -1e9f, high_y = -1e9f;
    for (const MeshObject& object : model.objects) {
        if (marker(object) == stretch) continue;
        for (const MeshVertex& v : object.vertices) {
            if (stretch && std::fabs(v.z) >= 2) continue;
            low_x = std::min(low_x, v.x);
            low_y = std::min(low_y, v.y);
            high_x = std::max(high_x, v.x);
            high_y = std::max(high_y, v.y);
        }
    }
    Footprint foot;
    foot.width = width;
    foot.depth = depth;
    if (low_x > high_x) return foot;
    foot.x = low_x;
    foot.y = low_y;
    if (!stretch) {
        foot.width = static_cast<int>((high_x - low_x + 100) / kCell);
        foot.depth = static_cast<int>((high_y - low_y + 100) / kCell);
    } else if (high_x > low_x && high_y > low_y) {
        foot.scale_x = width * kCell / (high_x - low_x);
        foot.scale_y = depth * kCell / (high_y - low_y);
        foot.scale_z = std::max(foot.scale_x, foot.scale_y);
    }
    return foot;
}

void add_object(Textures& textures, const Model& model, const Footprint& foot, const MapObject& object) {
    // Turned in quarters about the corner of the model. After half and three quarter turns the original moves it back
    // by one cell only, not by its size.
    const int turn = object.rotation & 3;
    const float shift_x = turn == 1 ? foot.depth * kCell : turn == 2 ? kCell : 0;
    const float shift_y = turn == 2 ? foot.depth * kCell : turn == 3 ? kCell : 0;
    for (const MeshObject& part : model.objects) {
        if (marker(part)) continue;
        for (const Face& face : part.faces) {
            const std::string texture =
                face.material < model.materials.size() ? model.materials[face.material].texture : "";
            std::vector<Scene::Point>& out = textures.points("elemtxt/" + texture + ".3df");
            for (const uint16_t index : face.vertex) {
                const MeshVertex& v = part.vertices.at(index);
                float x = (v.x - foot.x) * foot.scale_x, y = (v.y - foot.y) * foot.scale_y;
                for (int i = 0; i < turn; ++i) {
                    const float old = x;
                    x = -y;
                    y = old;
                }
                out.push_back({x + shift_x + object.x * kCell, y + shift_y + object.y * kCell,
                               v.z * foot.scale_z - object.flags * kLevel, v.u, v.v});
            }
        }
    }
}

}  // namespace

std::vector<Camera> parse_seq(const std::string& text) {
    std::istringstream in(text);
    int count = 0;
    if (!(in >> count) || count < 1 || count > 64) throw std::runtime_error(".seq: bad count");
    std::vector<Camera> cameras;
    for (int i = 0; i < count; ++i) {
        Camera c{};
        float unused = 0;
        if (!(in >> c.heading >> c.pitch >> c.x >> c.y >> c.z >> unused)) throw std::runtime_error(".seq: short");
        cameras.push_back(c);
    }
    return cameras;
}

void add_ground(Scene& scene, const Ground& ground, Renderer& renderer) {
    const size_t first = scene.batches.size();
    for (const Image& texture : ground.textures)
        scene.batches.push_back(
            {renderer.add_texture(texture.pixels.empty() ? Image{1, 1, {0xFF000000u}} : texture), {}});
    scene.ground = scene.batches.size();
    for (int y = 0; y < ground.height; ++y)
        for (int x = 0; x < ground.width; ++x) {
            const size_t index = ground.cells[static_cast<size_t>(y) * ground.width + x];
            if (index < ground.textures.size()) add_cell(scene.batches[first + index].points, ground, x, y);
        }
}

Scene load_scene(const PakSet& paks, const std::string& name, Renderer& renderer) {
    const Map map = load_map(paks, name);
    Ground ground;
    ground.width = map.field.width;
    ground.height = map.field.height;
    for (const Cell& cell : map.field.cells) {
        ground.cells.push_back(cell.texture);
        ground.levels.push_back(std::min<uint8_t>(cell.rest[4], 4));
    }
    for (const std::string& texture : map.field.textures) {
        const std::string file = "bkg/" + texture + ".3df";
        ground.textures.push_back(paks.contains(file) ? decode_3df(paks.read(file)) : Image());
    }
    Scene scene;
    add_ground(scene, ground, renderer);

    const std::map<std::string, ObstacleClass> classes = load_obstacle_classes(paks);
    Textures textures(scene, paks, renderer);
    struct Loaded {
        std::vector<Model> parts;
        Footprint foot;
    };
    std::map<std::string, Loaded> models;
    for (const MapObject& object : map.objects) {
        const auto type = classes.find(lower(object.kind));
        if (type == classes.end()) continue;
        auto found = models.find(type->first);
        if (found == models.end()) {
            const ObstacleClass& c = type->second;
            Loaded loaded;
            if (!c.still.empty()) loaded.parts.push_back(load_model(paks, "elements/" + c.still + ".msh"));
            // Of the animated classes only the gates show their moving part while they rest; what moves on the others
            // is pulled in (turrets) or a beam of light.
            if (c.still.empty() || lower(c.model).rfind("gat", 0) == 0) {
                loaded.parts.push_back(load_model(paks, "elements/" + c.model + ".msh"));
                const std::string animation = "elements/" + c.model + ".msa";
                if (paks.contains(animation)) rest(loaded.parts.back(), parse_animation(paks.read(animation)));
            }
            loaded.foot = footprint(loaded.parts.front(), c.width, c.depth);
            found = models.emplace(type->first, std::move(loaded)).first;
        }
        for (const Model& model : found->second.parts) add_object(textures, model, found->second.foot, object);
    }
    return scene;
}

Image render_preview(const Scene& scene, const Camera& camera, Renderer& renderer) {
    Image image{kPreviewWidth, kPreviewHeight, {}};
    image.pixels.assign(static_cast<size_t>(kPreviewWidth) * kPreviewHeight, 0xFF000000u);
    if (!renderer.begin_frame(kPreviewWidth, kPreviewHeight, 0)) return image;
    const float tilt = -camera.pitch * kTurn, heading = camera.heading * kTurn, distance = -camera.z;
    const float ct = std::cos(tilt), st = std::sin(tilt), ch = std::cos(heading), sh = std::sin(heading);

    struct Seen {
        float right, down, depth, u, v;
    };
    std::vector<Vertex> vertices;
    for (size_t at = 0; at < scene.batches.size(); ++at) {
        const Scene::Batch& batch = scene.batches[at];
        if (at == scene.ground) renderer.clear_depth();
        vertices.clear();
        for (size_t i = 0; i + 2 < batch.points.size(); i += 3) {
            Seen in[3], out[4];
            for (int k = 0; k < 3; ++k) {
                const Scene::Point& p = batch.points[i + k];
                const float dx = p.x - camera.x, dy = p.y - camera.y;
                const float y = dx * sh + dy * ch - distance * st, z = p.z - distance * ct;
                in[k] = {dx * ch - dy * sh, ct * y - st * z, -st * y - ct * z, p.u, p.v};
            }
            // Cut off what is nearer than the renderer takes.
            int count = 0;
            for (int k = 0; k < 3; ++k) {
                const Seen& a = in[k];
                const Seen& b = in[(k + 1) % 3];
                if (a.depth >= kNearDepth) out[count++] = a;
                if ((a.depth >= kNearDepth) != (b.depth >= kNearDepth)) {
                    const float t = (kNearDepth - a.depth) / (b.depth - a.depth);
                    out[count++] = {a.right + t * (b.right - a.right), a.down + t * (b.down - a.down), kNearDepth,
                                    a.u + t * (b.u - a.u), a.v + t * (b.v - a.v)};
                }
            }
            const auto project = [](const Seen& s) {
                return Vertex{kPreviewWidth / 2.0f + kFocalX * s.right / s.depth,
                              kPreviewHeight / 2.0f + kFocalY * s.down / s.depth, s.u, s.v, s.depth};
            };
            for (int k = 2; k < count; ++k)
                vertices.insert(vertices.end(), {project(out[0]), project(out[k - 1]), project(out[k])});
        }
        renderer.draw(batch.texture, vertices.data(), static_cast<int>(vertices.size()));
    }
    Image seen;
    return renderer.end_frame(&seen) ? seen : image;
}

}  // namespace rr
