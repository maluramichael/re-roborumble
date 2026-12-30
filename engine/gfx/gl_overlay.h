// The overlay of Renderer::set_overlay() on OpenGL: one see-through quad over the finished frame.
#pragma once
#include <cstdint>

#include "re/gl/api.h"
#include "re/gl/program.h"

namespace re::perf {
struct Image;
}

namespace rr {

class GlOverlay {
public:
    // Throws std::runtime_error.
    explicit GlOverlay(const re::gl::Api& api);
    ~GlOverlay();
    GlOverlay(const GlOverlay&) = delete;
    GlOverlay& operator=(const GlOverlay&) = delete;

    // Into the bound frame of this size, after it was read back. Program, blending, depth test, vertex array and
    // texture 0 are its own afterwards: the next frame has to set these again.
    void draw(const re::perf::Image& image, int width, int height);

private:
    const re::gl::Api& gl_;
    re::gl::Program program_;
    re::gl::GLuint texture_ = 0, no_corners_ = 0;
    std::uint32_t revision_ = 0;
};

}  // namespace rr
