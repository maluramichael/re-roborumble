// The overlay of Renderer::set_overlay() on Direct3D 9: one see-through quad over the finished frame.
#pragma once
#include <d3d9.h>

#include <cstdint>

#include <re/com_ptr.h>

namespace re::perf {
struct Image;
}

namespace rr {

class D3d9Overlay {
public:
    // A scene of its own, after the frame was read back. It leaves no pixel shader, depth test off and blending on:
    // the next frame has to set these again.
    void draw(IDirect3DDevice9* device, const re::perf::Image& image);

private:
    bool upload(IDirect3DDevice9* device, const re::perf::Image& image);

    re::ComPtr<IDirect3DTexture9> texture_;  // managed pool: survives Reset
    int width_ = 0, height_ = 0;
    std::uint32_t revision_ = 0;
};

}  // namespace rr
