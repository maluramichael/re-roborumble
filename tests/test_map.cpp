#include <array>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/pak.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

std::vector<uint8_t> bytes(const std::string& text) {
    return {text.begin(), text.end()};
}

bool ends(const std::string& name, const char* suffix) {
    const std::string s = suffix;
    return name.size() > s.size() && name.compare(name.size() - s.size(), s.size(), s) == 0;
}

template <class Parse>
bool rejects(Parse parse) {
    try {
        parse();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}  // namespace

// The object matrix leads out of the object, so a vertex goes through its inverse: a row of length 2 halves.
RE_TEST(a_scaled_object_matrix_is_inverted) {
    rr::MeshObject part;
    part.point = {1, 1, 1};
    part.matrix = {0, 2, 0, -1, 0, 0, 0, 0, 1};
    const std::array<float, 12> still{1, 0, 0, 0, 1, 0, 0, 0, 1, 10, 20, 30};
    const std::array<float, 3> at = rr::frame_vertex(part, still, rr::MeshVertex{5, 7, 9, 0, 0});
    check(at[0] == 13 && at[1] == 16 && at[2] == 38, "by the inverse, then moved");
}

RE_TEST(mesh_reads_the_text_form) {
    const std::string text =
        "Mesh: box\r\nVertices: 3\r\n"
        " X: 1.0 Y: 2.0 Z: 3.0 U: 0 V: 1 nX: 0 nY: 0 nZ: -1\r\n"
        " X: 4 Y: 5 Z: 6 U: 0.5 V: 0 nX: 0 nY: 0 nZ: -1\r\n"
        " X: 7 Y: 8 Z: 9 U: 1 V: 1 nX: 0 nY: 0 nZ: -1\r\n"
        "Faces: 2\r\n"
        " A: 0 B: 1 C: 2 nX: 0 nY: 0 nZ: -1 Smoothing: 513 Material: Material #1\r\n"
        " A: 2 B: 1 C: 0 nX: 0 nY: 0 nZ: 1 Smoothing: 0 Material: RUST\r\n"
        "Matrix:\r\n1 0 0\r\n0 0 -1\r\n0 1 0\r\nTranslation:\r\n50 60 -70\r\n"
        "OmniLight: X: 1 Y: 2 Z: 3\r\n";
    const rr::Model m = rr::parse_mesh(bytes(text), bytes("rust,MET3\r\n"));
    check(m.objects.size() == 1 && m.objects[0].name == "box" && m.objects[0].vertices.size() == 3, "object");
    check(m.objects[0].vertices[1].y == 5 && m.objects[0].vertices[1].u == 0.5f, "vertex");
    check(m.objects[0].vertices[0].v == 0 && m.objects[0].vertices[1].v == 1, "v counts from the top");
    check(m.materials.size() == 2 && m.materials[0].texture == "MET3" && m.materials[1].name == "Material #1",
          "materials of the .txt first, unknown ones without a texture");
    check(m.objects[0].faces[0].material == 1 && m.objects[0].faces[0].smoothing == 513 &&
              m.objects[0].faces[1].material == 0,
          "faces");
    check(m.objects[0].matrix[5] == -1 && m.objects[0].point[2] == -70, "matrix and translation");
    check(rejects([] { rr::parse_mesh(bytes("Mesh: a\r\n A: 0 B: 0 C: 0 Smoothing: 0 Material: x\r\n"), {}); }),
          "a face without its vertices is rejected");
    check(rejects([] { rr::parse_mesh(bytes("BMSH\xff\xff"), {}); }), "a short binary file is rejected");
    check(rejects([] { rr::parse_animation(bytes("BMSA")); }), "a short animation is rejected");
}

RE_TEST(mesh_binary_takes_textures_from_the_txt) {
    // Two materials (OLD for "a", KEPT for "ANI-b"), one object with one vertex and no face.
    std::string data = "BMSH";
    const auto u32 = [](uint32_t n) { return std::string(reinterpret_cast<const char*>(&n), 4); };
    data += std::string("\2\0", 2) + "\1a\3OLD\5ANI-b\4KEPT";
    const float vertex[5] = {1, 2, 3, 0.5f, 0.25f};
    const std::string body =
        "\1o" + u32(1) + std::string(reinterpret_cast<const char*>(vertex), sizeof(vertex)) + u32(0);
    data += u32(1) + u32(static_cast<uint32_t>(data.size() + 8 + body.size())) + body;
    const rr::Model m = rr::parse_mesh(bytes(data), bytes("A,NEW\r\nANI-b,SEQUENCE\\00\r\n"));
    check(m.materials[0].texture == "NEW", "the .txt names the texture");
    check(m.materials[1].texture == "KEPT", "but not for an animated one");
    check(m.objects[0].vertices[0].u == 0.5f && m.objects[0].vertices[0].v == 0.75f, "v counts from the top");
}

RE_TEST_DATA(map_reads_all_maps) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const auto classes = rr::load_obstacle_classes(paks);
    const std::vector<std::string> names = rr::map_names(paks);
    std::set<std::string> kinds;
    int loaded = 0;
    size_t objects = 0;
    for (const std::string& name : names) {
        try {
            const rr::Map map = rr::load_map(paks, name);
            for (const rr::MapObject& object : map.objects) {
                const std::string kind = rr::lower(object.kind);
                if (classes.count(kind) != 1) check(false, name + ": unknown object " + object.kind);
                kinds.insert(kind);
            }
            objects += map.objects.size();
            ++loaded;
        } catch (const std::runtime_error& error) {
            check(false, name + ": " + error.what());
        }
    }
    check(names.size() == 44 && loaded == 44, std::to_string(loaded) + " of " + std::to_string(names.size()) + " maps");
    check(objects == 13490, std::to_string(objects) + " placed objects");

    // Every obstacle that stands on a map has its model, and the model its textures.
    const rr::MaterialTable table = rr::material_table(paks);
    std::set<std::string> missing;
    for (const std::string& kind : kinds) {
        const auto found = classes.find(kind);
        if (found == classes.end()) continue;
        for (const std::string& part : {found->second.model, found->second.still}) {
            if (part.empty()) continue;
            try {
                const rr::Model drawn = rr::load_drawn_model(paks, "elements/" + part + ".msh", "elemtxt/", table);
                for (const rr::Material& material : drawn.materials) {
                    const std::string file = material.texture + ".3df";
                    if (material.texture.empty()) continue;
                    if (paks.contains(file))
                        rr::decode_3df(paks.read(file));
                    else
                        missing.insert(rr::lower(material.texture));
                }
            } catch (const std::runtime_error& error) {
                check(false, part + ": " + error.what());
            }
        }
    }
    // The floor switch names a texture the game does not ship.
    check(missing == std::set<std::string>{"elemtxt/switch"},
          std::to_string(missing.size()) + " obstacle textures are missing");
    re::test::progress("maps", loaded, static_cast<int>(names.size()));
}

// The first line of a material name counts for every model (rr_soft.exe 0x407450): MAT0 is that of con_arm, the first
// obstacle class, and the heads take the names of the heads before them.
RE_TEST_DATA(mesh_shares_material_names) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    const rr::MaterialTable table = rr::material_table(paks);
    for (const auto& [name, texture] : {std::pair{"MAT0", "elemtxt/REMIE3"}, std::pair{"00", "elemtxt/SPOT"},
                                        std::pair{"0NITY", "txt/NITY"}, std::pair{"0WEAPON", "txt/REDBRON"}})
        check(table.count(name) && table.at(name) == texture, std::string(name) + " is not " + texture);
    const rr::Model eraser = rr::load_drawn_model(paks, "robots/eraser.msh", "txt/", table);
    bool found = false;
    for (const rr::Material& material : eraser.materials)
        if (material.name == "0WEAPON") found = material.texture == "txt/REDBRON";
    check(found, "the eraser does not take the texture of the heat guided rocket");
}

RE_TEST_DATA(mesh_reads_all_models) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    int models = 0, animations = 0;
    for (const std::string& name : paks.names()) {
        try {
            if (ends(name, ".msh")) {
                rr::load_model(paks, name);
                ++models;
            } else if (ends(name, ".msa") && name != "elements/metal.msa") {  // shipped too short
                rr::parse_animation(paks.read(name));
                ++animations;
            }
        } catch (const std::runtime_error& error) {
            check(false, name + ": " + error.what());
        }
    }
    check(models == 244 && animations == 157,
          std::to_string(models) + " models, " + std::to_string(animations) + " animations");
}

// rr_soft.exe 0x4078e4: u in hundredths first, then u and v rounded to whole texels, counted from the tile of the
// model.
RE_TEST(mesh_snaps_to_texels) {
    const std::string text =
        "Mesh: box\r\nVertices: 3\r\n"
        " X: 0 Y: 0 Z: 0 U: 3.66826 V: 0.2 nX: 0 nY: 0 nZ: -1\r\n"
        " X: 1 Y: 0 Z: 0 U: 3.9 V: 0.5 nX: 0 nY: 0 nZ: -1\r\n"
        " X: 0 Y: 1 Z: 0 U: 3.7 V: 0.3 nX: 0 nY: 0 nZ: -1\r\n"
        "Faces: 1\r\n A: 0 B: 1 C: 2 nX: 0 nY: 0 nZ: -1 Smoothing: 0 Material: RUST\r\n";
    rr::Model m = rr::parse_mesh(bytes(text), bytes("rust,MET3\r\n"));
    rr::snap_to_texels(m, [](const rr::Material&) { return std::array<int, 2>{256, 128}; });
    const auto& v = m.objects[0].vertices;
    // u 3.66826 is 3.66 in hundredths, the model lies on tile 3 of u and 0 of v: (3.66 - 3) * 256 = 168.96 -> 169.
    check(v[0].u == 937.0f / 256 && v[1].u == 998.0f / 256 && v[2].u == 947.0f / 256, "u on whole texels");
    check(v[0].v == 102.0f / 128 && v[1].v == 0.5f && v[2].v == 90.0f / 128, "v on whole texels");
}
