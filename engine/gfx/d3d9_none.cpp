// Systems without Direct3D 9: the caller falls back to software.
#include "gfx/renderer.h"

namespace rr {

std::unique_ptr<Renderer> make_d3d9_renderer(HWND__*) {
    return nullptr;
}

}  // namespace rr
