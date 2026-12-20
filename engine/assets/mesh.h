// Models (.msh) and their animations (.msa). A model is binary ("BMSH") or, for 80 of them, the text export of the
// modelling tool. The textures of its materials are named in the .txt next to it.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "assets/pak.h"

namespace rr {

struct Material {
    std::string name, texture;  // texture without folder and extension, empty if none is named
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
    std::array<float, 9> matrix{1, 0, 0, 0, 1, 0, 0, 0, 1};  // probably the axes of the object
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

}  // namespace rr
