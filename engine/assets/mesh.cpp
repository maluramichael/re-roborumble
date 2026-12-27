#include "assets/mesh.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <stdexcept>

#include "assets/text.h"
#include "assets/texture.h"

namespace rr {
namespace {

constexpr float kFarthest = 1e6f;  // the largest coordinate of the game is 99000

void need(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

template <class Numbers>
void need_near(const Numbers& numbers, const char* what) {
    need(std::all_of(std::begin(numbers), std::end(numbers), [](float v) { return std::fabs(v) <= kFarthest; }), what);
}

// Little endian reader that never leaves its range.
struct Reader {
    const uint8_t* data;
    size_t size, pos = 0;

    const uint8_t* take(size_t count) {
        need(count <= size - pos, "mesh: file ends early");
        const uint8_t* at = data + pos;
        pos += count;
        return at;
    }
    template <class T>
    T get() {
        T value;
        std::memcpy(&value, take(sizeof(T)), sizeof(T));
        return value;
    }
    std::string name() {
        const size_t length = get<uint8_t>();
        const uint8_t* at = take(length);
        // Up to the first NUL, as the original compares them: effect/cl.msh pads its material names.
        return {at, std::find(at, at + length, uint8_t{0})};
    }
};

Model parse_binary(const std::vector<uint8_t>& data) {
    Reader in{data.data(), data.size()};
    in.take(4);
    Model model;
    for (int i = in.get<uint16_t>(); i > 0; --i) {
        Material m;
        m.name = in.name();
        m.texture = in.name();
        model.materials.push_back(m);
    }
    // Chunks: u32 type, u32 end of the chunk in the file.
    while (in.pos < in.size) {
        const uint32_t type = in.get<uint32_t>(), end = in.get<uint32_t>();
        need(end > in.pos && end <= in.size, "mesh: bad chunk end");
        Reader body{data.data(), end, in.pos};
        const std::string name = body.name();
        if (type == 1) {
            MeshObject object;
            object.name = name;
            const uint32_t vertices = body.get<uint32_t>();
            need(vertices <= (end - body.pos) / sizeof(MeshVertex), "mesh: too many vertices");
            object.vertices.resize(vertices);
            for (MeshVertex& v : object.vertices) v = body.get<MeshVertex>();
            const uint32_t faces = body.get<uint32_t>();
            need(faces <= (end - body.pos) / 16, "mesh: too many faces");
            object.faces.resize(faces);
            for (Face& f : object.faces) {
                for (uint16_t& index : f.vertex) index = body.get<uint16_t>();
                body.get<uint16_t>();  // always 0
                f.smoothing = body.get<uint32_t>();
                f.material = body.get<uint32_t>();
            }
            model.objects.push_back(std::move(object));
        } else {
            need((type == 2 || type == 3) && !model.objects.empty(), "mesh: unknown chunk");
            if (type == 2)
                model.objects.back().matrix = body.get<std::array<float, 9>>();
            else
                model.objects.back().point = body.get<std::array<float, 3>>();
        }
        need(body.pos == end, "mesh: chunk size does not match");
        in.pos = end;
    }
    return model;
}

// The .txt next to a model: one "material,texture" per line.
std::vector<Material> sidecar_materials(const std::vector<uint8_t>& sidecar) {
    std::vector<Material> materials;
    for (const std::string& line : text_lines(sidecar)) {
        const std::vector<std::string> f = split(line, ',');
        if (f.size() < 2) continue;
        std::string texture = f[1];
        // "txt\cat\Cat" names a sequence of pictures (the caterpillar legs), here its first one.
        if (lower(texture).rfind("txt\\", 0) == 0) {
            texture = texture.substr(4) + "0";
            std::replace(texture.begin(), texture.end(), '\\', '/');
        } else if (lower(texture).rfind("effect\\", 0) == 0) {
            // "EFFECT\JETPACK\JET00", the flame of the jet pack: its pictures count with two digits (0x4615a0).
            texture = lower(texture) + "00";
            std::replace(texture.begin(), texture.end(), '\\', '/');
        }
        materials.push_back({f[0], texture});
    }
    return materials;
}

// rr_soft.exe 0x407450: the textures of the materials come from the .txt, also for a binary model, whose header can
// name another one (LASDZIA of robots/laser.msh is REDBRON). "ANI..." names a sequence and "ice_texture" a texture
// made by the game, neither a .3df. This is the .txt of the model alone, material_table is that of the original.
void apply_sidecar(Model& model, const std::vector<uint8_t>& sidecar) {
    for (const Material& named : sidecar_materials(sidecar)) {
        const bool sequence = lower(named.name).rfind("ani", 0) == 0 && named.texture.rfind("effect/", 0) != 0;
        if (named.texture.empty() || named.texture == "ice_texture" || sequence) continue;
        for (Material& m : model.materials)
            if (lower(m.name) == lower(named.name)) m.texture = named.texture;
    }
}

// "Mesh:", "Vertices: n" and its lines, "Faces: n" and its lines, "Matrix:" with three rows, "Translation:" with one.
// Lights of the scene (OmniLight, SpotLight) are not part of the model.
Model parse_text(const std::vector<uint8_t>& data, const std::vector<uint8_t>& sidecar) {
    Model model;
    model.materials = sidecar_materials(sidecar);
    const auto material = [&](const std::string& name) {
        for (size_t i = 0; i < model.materials.size(); ++i)
            if (lower(model.materials[i].name) == lower(name)) return static_cast<uint32_t>(i);
        model.materials.push_back({name, std::string()});
        return static_cast<uint32_t>(model.materials.size() - 1);
    };
    const std::vector<std::string> lines = text_lines(data);
    MeshObject* object = nullptr;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string& line = lines[i];
        if (line.rfind("Mesh:", 0) == 0) {
            model.objects.emplace_back();
            object = &model.objects.back();
            object->name = trimmed(line.substr(5));
        } else if (line.rfind("X:", 0) == 0) {
            MeshVertex v{};
            need(
                object && std::sscanf(line.c_str(), "X: %f Y: %f Z: %f U: %f V: %f", &v.x, &v.y, &v.z, &v.u, &v.v) == 5,
                "mesh: bad vertex line");
            object->vertices.push_back(v);
        } else if (line.rfind("A:", 0) == 0) {
            int a = 0, b = 0, c = 0;
            const size_t smoothing = line.find("Smoothing:"), name = line.find("Material:");
            need(object && std::sscanf(line.c_str(), "A: %d B: %d C: %d", &a, &b, &c) == 3 &&
                     smoothing != std::string::npos && name != std::string::npos,
                 "mesh: bad face line");
            Face f{};
            f.vertex = {static_cast<uint16_t>(a), static_cast<uint16_t>(b), static_cast<uint16_t>(c)};
            f.smoothing = static_cast<uint32_t>(std::strtoul(line.c_str() + smoothing + 10, nullptr, 10));
            f.material = material(trimmed(line.substr(name + 9)));
            object->faces.push_back(f);
        } else if (line == "Matrix:") {
            need(object && i + 3 < lines.size(), "mesh: matrix ends early");
            for (int row = 0; row < 3; ++row) {
                float* m = &object->matrix[row * 3];
                ++i;
                need(std::sscanf(lines[i].c_str(), "%f %f %f", m, m + 1, m + 2) == 3, "mesh: bad matrix");
            }
        } else if (line == "Translation:") {
            float* p = object ? object->point.data() : nullptr;
            need(p && i + 1 < lines.size(), "mesh: translation ends early");
            ++i;
            need(std::sscanf(lines[i].c_str(), "%f %f %f", p, p + 1, p + 2) == 3, "mesh: bad translation");
        }
    }
    return model;
}

}  // namespace

Model parse_mesh(const std::vector<uint8_t>& data, const std::vector<uint8_t>& sidecar) {
    const bool binary = data.size() >= 4 && std::memcmp(data.data(), "BMSH", 4) == 0;
    Model model = binary ? parse_binary(data) : parse_text(data, sidecar);
    if (binary) apply_sidecar(model, sidecar);
    // Both forms count v from the bottom of the texture (rr_soft.exe 0x407d24 stores 1 - v).
    for (MeshObject& object : model.objects)
        for (MeshVertex& v : object.vertices) v.v = 1 - v.v;
    // elements/redstill.msh is empty: nothing stands there.
    for (const MeshObject& object : model.objects) {
        need_near(object.matrix, "mesh: bad matrix");
        need_near(object.point, "mesh: bad pivot");
        for (const MeshVertex& v : object.vertices) {
            need_near(std::array{v.x, v.y, v.z}, "mesh: vertex out of range");
            // elements/lighthan.msh has a u of 1.7e38 on a face that is not drawn.
            need(std::isfinite(v.u) && std::isfinite(v.v), "mesh: bad texture coordinates");
        }
        for (const Face& face : object.faces)
            for (const uint16_t index : face.vertex)
                need(index < object.vertices.size(), "mesh: face index out of range");
    }
    return model;
}

Animation parse_animation(const std::vector<uint8_t>& data) {
    Reader in{data.data(), data.size()};
    need(std::memcmp(in.take(4), "BMSA", 4) == 0, "animation: no BMSA header");
    const uint32_t frames = in.get<uint32_t>(), count = in.get<uint32_t>();
    Animation animation;
    for (uint32_t i = 0; i < count; ++i) animation.objects.push_back(in.name());
    // Records of u16 object index and twelve floats.
    need(count > 0 && static_cast<uint64_t>(frames) * count * 50 == in.size - in.pos,
         "animation: record size does not match");
    animation.frames.resize(frames);
    for (auto& frame : animation.frames) {
        frame.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            need(in.get<uint16_t>() == i, "animation: record order");
            frame[i] = in.get<std::array<float, 12>>();
            need_near(frame[i], "animation: matrix out of range");
        }
    }
    return animation;
}

std::array<float, 3> frame_vertex(const MeshObject& part, const std::array<float, 12>& frame,
                                  const MeshVertex& vertex) {
    const float d[3] = {vertex.x - part.point[0], vertex.y - part.point[1], vertex.z - part.point[2]};
    float local[3];
    // The matrix of an object is where it stood in the editor, so its inverse leads into the object. The rows are at
    // right angles, some longer than 1 (four legs up to 1.68, the floor of the cube 0.81): divided by the square.
    for (int i = 0; i < 3; ++i) {
        const float a = part.matrix[3 * i], b = part.matrix[3 * i + 1], c = part.matrix[3 * i + 2];
        const float square = a * a + b * b + c * c;
        local[i] = square > 0 ? (d[0] * a + d[1] * b + d[2] * c) / square : 0;
    }
    std::array<float, 3> at;
    for (int i = 0; i < 3; ++i)
        at[i] = local[0] * frame[i] + local[1] * frame[3 + i] + local[2] * frame[6 + i] + frame[9 + i];
    return at;
}

Model load_model(const PakSet& paks, const std::string& path) {
    const std::string sidecar = path.substr(0, path.rfind('.')) + ".txt";
    return parse_mesh(paks.read(path), paks.contains(sidecar) ? paks.read(sidecar) : std::vector<uint8_t>());
}

void snap_to_texels(Model& model, const std::function<std::array<int, 2>(const Material&)>& size) {
    // u in hundredths, rounded down but for the ties (0x407aa3: round(u * 100 - 0.5) * 0.01, stored as float).
    for (MeshObject& object : model.objects)
        for (MeshVertex& v : object.vertices)
            v.u = static_cast<float>(std::nearbyint(static_cast<double>(v.u) * 100.0 - 0.5) * 0.01);
    // The tile of the whole model, when it lies on one (0x407b33): the integer part of the smallest and the largest.
    double low_u = 1e9, low_v = 1e9, high_u = -1e9, high_v = -1e9;
    for (const MeshObject& object : model.objects)
        for (const MeshVertex& v : object.vertices) {
            low_u = std::min<double>(low_u, v.u);
            high_u = std::max<double>(high_u, v.u);
            low_v = std::min<double>(low_v, v.v);
            high_v = std::max<double>(high_v, v.v);
        }
    const auto tile = [](double x) { return std::nearbyint(x - 0.4999999); };
    double base_u = 0, base_v = 0;
    if (tile(low_u) == tile(high_u) && tile(low_v) == tile(high_v)) base_u = tile(low_u), base_v = tile(low_v);

    for (MeshObject& object : model.objects) {
        std::vector<bool> done(object.vertices.size());
        for (const Face& face : object.faces) {
            if (face.material >= model.materials.size()) continue;
            const std::array<int, 2> texels = size(model.materials[face.material]);
            if (texels[0] <= 0 || texels[1] <= 0) continue;
            for (const uint16_t index : face.vertex) {
                if (done[index]) continue;
                done[index] = true;
                MeshVertex& v = object.vertices[index];
                // The texel, 0x407c41: (u - tile) * width and (v - tile) * height, rounded to even on a tie.
                v.u = static_cast<float>((std::nearbyint((v.u - base_u) * texels[0]) + base_u * texels[0]) / texels[0]);
                v.v = static_cast<float>((std::nearbyint((v.v - base_v) * texels[1]) + base_v * texels[1]) / texels[1]);
            }
        }
    }
}

MaterialTable material_table(const PakSet& paks) {
    MaterialTable table;
    const auto add = [&](const std::string& model, const char* folder) {
        const std::string file = model + ".txt";
        if (!paks.contains(file)) return;
        // ANI names stand for sequences and stay with the model; ice_texture is effect/ice (0x407450, 0x48f7ed).
        for (const Material& m : sidecar_materials(paks.read(file))) {
            if (lower(m.name).rfind("ani", 0) == 0) continue;
            table.emplace(m.name, m.texture.empty()            ? std::string()
                                  : m.texture == "ice_texture" ? std::string("effect/ice")
                                                               : folder + m.texture);
        }
    };
    // The order of rr_soft.exe 0x4abf74, once when the program starts: the obstacle classes of obstcls.dat (0x4583d0,
    // the moving model of an animated one before its still one), the heads and then the legs of reflux.ini (0x443c80),
    // then the effects (0x477950, 0x40df00).
    for (const std::string& line : text_lines(paks.read("obstcls.dat"))) {
        const std::vector<std::string> f = split(line, ',');
        if (f.size() < 2) continue;
        add("elements/" + f[1], "elemtxt/");
        if (f.size() > 4 && paks.contains("elements/" + f[1] + ".msa")) add("elements/" + f[4], "elemtxt/");
    }
    const std::vector<uint8_t> reflux = paks.read("reflux.ini");
    for (const auto& [kind, count] : {std::pair{"Head", "HeadCount"}, std::pair{"Legs", "LegCount"}}) {
        const int parts = whole_number(ini_value(reflux, "Parts", count, "reflux.ini"), "reflux.ini: number of parts");
        for (int i = 0; i < parts; ++i)
            add("robots/" + ini_value(reflux, kind + std::to_string(i), "PartFile", "reflux.ini"), "txt/");
    }
    for (const char* name :
         {"speed", "turnspd", "firepwr", "range", "b-ffreq", "b-shield", "b-cloak", "b-maxwep", "b-maxdef"})
        add(std::string("effect/") + name, "txt/");
    for (const char* model : {"robots/cube",        "effect/jetflame",
                              "effect/boost_1",     "effect/boost_2",
                              "effect/boost_3",     "effect/boost_4",
                              "effect/rocket",      "effect/bullet",
                              "effect/grenade",     "effect/xplode",
                              "effect/xplode3",     "effect/teleport",
                              "effect/disturb",     "effect/nuke",
                              "effect/kometa05",    "effect/sw_glow",
                              "effect/tornado",     "effect/chaingun",
                              "effect/granat",      "effect/pipe",
                              "effect/cl",          "effect/qlka",
                              "effect/aliensp",     "robots/bigt",
                              "robots/eyes",        "effect/shot",
                              "effect/base/baza_g", "effect/base/baza_y",
                              "effect/base/baza_r", "effect/romb/romb-1",
                              "effect/romb/romb-2", "effect/romb/romb-3",
                              "effect/romb/romb-4", "lev_01",
                              "effect/taran"})
        add(model, "txt/");
    return table;
}

Model load_drawn_model(const PakSet& paks, const std::string& path, const std::string& folder,
                       const MaterialTable& names) {
    Model model = load_model(paks, path);
    for (Material& material : model.materials) {
        const auto named = names.find(material.name);
        if (named != names.end() && !named->second.empty())
            material.texture = named->second;
        else if (!material.texture.empty() && material.texture.rfind("effect/", 0) != 0)
            material.texture = folder + material.texture;
    }
    snap_to_texels(model, [&](const Material& material) -> std::array<int, 2> {
        const std::string file = material.texture + ".3df";
        if (material.texture.empty() || !paks.contains(file)) return {0, 0};
        const Image image = decode_3df(paks.read(file));
        return {image.width, image.height};
    });
    return model;
}

}  // namespace rr
