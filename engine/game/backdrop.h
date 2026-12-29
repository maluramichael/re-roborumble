// What stands beside a 640x480 picture in a frame of other proportions: the picture itself, averaged to a
// few cells, darkened and stretched over the whole frame. The original has nothing of it, its screen is 640x480.
#pragma once
#include "game/layout.h"
#include "gfx/renderer.h"

namespace rr {

class Backdrop {
public:
    // renderer outlives this. Black until the first set().
    explicit Backdrop(Renderer& renderer);
    void set(const Image& picture);
    // Between the columns from and to of the frame, around the 640x480 picture that `picture` places. Nothing if the
    // borders of `layout` are black.
    void draw(const Layout& layout, const re::Fit& picture, float from, float to, uint32_t light = 0xFFFFFF) const;
    void draw(const Layout& layout, const re::Fit& picture) const {
        draw(layout, picture, 0, static_cast<float>(layout.frame_width));
    }

private:
    Renderer& renderer_;
    int texture_;
};

}  // namespace rr
