// Models (.msh) and their animations (.msa). A model is binary ("BMSH") or, for 80 of them, the text export of the
// modelling tool. The textures of its materials are named in the .txt next to it; the original reads all of them into
// one table by material name.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "assets/pak.h"

namespace rr {

struct Material {
    // texture without extension, empty if none is named. load_model: without folder, as the .txt of the model or its
    // header names it. load_drawn_model: with folder, as the original resolves it ("txt/MET3").
    std::string name, texture;
};

struct MeshVertex {
    float x, y, z, u, v;
};

struct Face {
    std::array<uint16_t, 3> vertex;
    uint32_t smoothing;  // smoothing groups, one bit each
    uint32_t material;   // index into Model::materials; a face of lighthan.msh points behind it
};

struct MeshObject {
    std::string name;
    std::vector<MeshVertex> vertices;
    std::vector<Face> faces;
    std::array<float, 9> matrix{1, 0, 0, 0, 1, 0, 0, 0, 1};  // the axes of the object, frame_vertex inverts it
    std::array<float, 3> point{};                            // probably its pivot
};

struct Model {
    std::vector<Material> materials;
    std::vector<MeshObject> objects;
};

struct Animation {
    std::vector<std::string> objects;                        // names, as in the model
    std::vector<std::vector<std::array<float, 12>>> frames;  // per frame one 3x4 matrix per object
};

// Where a vertex of a part is in a frame of its .msa (rr_soft.exe 0x4212a0): out of the axes of the part about its
// pivot, into those of the frame.
std::array<float, 3> frame_vertex(const MeshObject& part, const std::array<float, 12>& frame, const MeshVertex& vertex);

// All of these throw std::runtime_error. sidecar is the .txt of the model, v of a vertex counts from the top.
Model parse_mesh(const std::vector<uint8_t>& data, const std::vector<uint8_t>& sidecar);
Animation parse_animation(const std::vector<uint8_t>& data);
// path is a .msh in the archives.
Model load_model(const PakSet& paks, const std::string& path);

// u and v as the original hands them to its rasteriser, whole texels (rr_soft.exe 0x4078e4, when a model is first
// drawn): u is cut to hundredths first, then both are rounded to the texel, counted from the tile all of the model lies
// on. They stay fractions of the texture, now on texel borders. size is width and height of the texture of a material,
// 0 for one that is not there; a vertex takes the size of the first face that uses it.
void snap_to_texels(Model& model, const std::function<std::array<int, 2>(const Material&)>& size);
// Material name to texture with its folder, the one table rr_soft.exe keeps for all models (0x407450): the first line
// of a name counts, in the order in which the original loads the models. An empty texture keeps that of the model.
using MaterialTable = std::map<std::string, std::string>;
MaterialTable material_table(const PakSet& paks);
// load_model, then the textures out of names, then snap_to_texels with them. folder ("txt/" or "elemtxt/") is where
// the texture of a material is that names does not have.
Model load_drawn_model(const PakSet& paks, const std::string& path, const std::string& folder,
                       const MaterialTable& names);

}  // namespace rr
