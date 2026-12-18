// One interface, two backends that produce the same pixels: Direct3D 9 and a software rasterizer shown through GDI.
// Same pixel centres (x + 0.5, y + 0.5), top-left fill rule, point sampling, wrapping texture coordinates.
#pragma once
#include <cstdint>
#include <memory>

#include "gfx/image.h"

struct HWND__;

namespace rr {

// x, y in frame pixels from the top left; u, v in texture widths and heights.
struct Vertex {
    float x, y, u, v;
};

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual const char* name() const = 0;
    virtual int add_texture(const Image& image) = 0;
    // New pixels for a texture; the size stays.
    virtual void update_texture(int texture, const Image& image) = 0;
    // False: nothing can be drawn now (device lost).
    virtual bool begin_frame(int width, int height, uint32_t clear) = 0;
    // Triangle list; count is a multiple of 3.
    virtual void draw(int texture, const Vertex* vertices, int count) = 0;
    // Shows the frame in the window and copies it to readback if given.
    virtual bool end_frame(Image* readback) = 0;

    // A texture stretched over the rectangle.
    void draw_quad(int texture, float x, float y, float width, float height) {
        const Vertex a{x, y, 0, 0}, b{x + width, y, 1, 0}, c{x + width, y + height, 1, 1}, d{x, y + height, 0, 1};
        const Vertex triangles[] = {a, b, c, a, c, d};
        draw(texture, triangles, 6);
    }
};

// window may be null: frames are then only read back.
std::unique_ptr<Renderer> make_soft_renderer(HWND__* window);
// Null if d3d9.dll or a device is missing.
std::unique_ptr<Renderer> make_d3d9_renderer(HWND__* window);

}  // namespace rr
