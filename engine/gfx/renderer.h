// One interface, two backends that produce the same pixels: the graphics card (Direct3D 9 on Windows, OpenGL 3.3 on
// macOS and Linux) and a software rasterizer (shown through GDI or SDL).
// Same pixel centres (x + 0.5, y + 0.5), top-left fill rule, point sampling, wrapping texture coordinates, a depth
// buffer, perspective-correct textures and a light per corner.
#pragma once
#include <cmath>
#include <cstdint>
#include <memory>

#include "gfx/image.h"

struct HWND__;  // NOLINT(bugprone-reserved-identifier): the name windows.h gives it
namespace re::perf {
struct Image;
}

namespace rr {

// The nearest depth a vertex may have; the caller clips what is closer.
constexpr float kNearDepth = 10;

// What both backends do alike, so that their pixels are the same. Corners are snapped to 1/16 pixel.
inline float snap(float v) {
    const float t = v * 16 + 0.5f;
    // floor() is a call in a 32 bit build: a whole number does it for everything a frame holds.
    if (!(std::fabs(t) < 1e9f)) return std::floor(t) / 16;
    const int whole = static_cast<int>(t);
    return static_cast<float>(whole - (t < static_cast<float>(whole))) / 16;
}
// The depth buffer value: it grows towards the eye and is kept in 24 bits. Away from 1 a float is finer than one step
// of that, so surfaces at the same depth get the same value in both backends and the later one wins.
inline float depth_value(float depth) {
    return depth > 0 ? 0.5f * kNearDepth * (1.0f / depth) : 0.75f;
}
// Added to u and v, in texels: a coordinate on a texel border falls to the same side in both backends.
constexpr float kTexelNudge = 3.25f / 1024;
// Added to a lit texel before it is cut to a whole step, for the same reason; light.hlsl has the same number.
constexpr double kLightNudge = 1.0 / 1024;

// The 16 bit colour of the original, 5 bits of red and blue and 6 of green, spread over 8 bits again.
inline uint32_t rgb565(uint32_t colour) {
    return (colour & 0xFFF8FCF8u) | (colour >> 5 & 0x070007u) | (colour >> 6 & 0x000300u);
}

// x, y in frame pixels from the top left; u, v in texture widths and heights. depth is the distance along the view, at
// least kNearDepth: nearer pixels cover farther ones and textures are perspective-correct. 0 is flat drawing, which
// lies in front of everything. light (0x00RRGGBB) is blended between the corners and multiplies the texel, 255 leaves
// it as it is. pair: see add_rows() of preview.cpp; on every even column of the frame v is this much less.
struct Vertex {
    float x, y, u, v;
    float depth = 0;
    uint32_t light = 0xFFFFFF;
    float pair = 0;
};

// A strip one pixel high: the columns [from, to) of the row y, to > from. first and last are what a corner on its left
// and on its right side has, in between it runs as in the two triangles of such a quad.
struct Row {
    struct End {
        float u, v, depth;
        uint32_t light;
    };
    int y, from, to;
    End first, last;
    float pair;  // as in Vertex
};

enum class Blend {
    kCover,
    kAdd,     // channel by channel up to white; the depth stays as it is
    kDarken,  // takes the share texel / 255 off each channel; the depth stays as it is
};

class Renderer {
public:
    virtual ~Renderer() = default;
    virtual const char* name() const = 0;
    virtual int add_texture(const Image& image) = 0;
    // How many textures there are.
    virtual size_t texture_count() const = 0;
    // Gives up every texture from number `keep` on: those of a mission that is over.
    virtual void drop_textures(size_t keep) = 0;
    // New pixels for a texture; the size stays.
    virtual void update_texture(int texture, const Image& image) = 0;
    // False: nothing can be drawn now (device lost).
    virtual bool begin_frame(int width, int height, uint32_t clear) = 0;
    // What is drawn after this covers what is there, however deep it lies.
    virtual void clear_depth() = 0;
    // How draw() puts its texels over what is there, kCover at the start of a frame.
    virtual void set_blend(Blend blend) = 0;
    // While on, draw() blends the four texels around a point instead of taking the nearest; off at the start of a
    // frame. draw_glow() always takes the nearest. Here the backends may differ by a few steps of a channel.
    virtual void set_filtering(bool on) = 0;
    // The gamma every texture is drawn with, those added before too. 1 changes nothing.
    virtual void set_gamma(float gamma) = 0;
    // Triangle list; count is a multiple of 3. A texel with alpha 0 leaves the pixel alone.
    virtual void draw(int texture, const Vertex* vertices, int count) = 0;
    // The same for rows, which is most of a mission: the pixels are those of draw() with the two triangles (left upper,
    // right upper, right lower) and (left upper, right lower, left lower) of each, for a fraction of the work.
    virtual void draw_rows(int texture, const Row* rows, int count) = 0;
    // The glow of the original (the vortex of a base): as draw(), but the texel is ORed bit by bit into what is there,
    // both in 16 bit colour, and the depth buffer is tested and left as it is. light is not used, unless lit: then the
    // texel is first multiplied by the light of the corners as draw() does it (the liquids).
    virtual void draw_glow(int texture, const Vertex* vertices, int count, bool lit) = 0;
    // Shows the frame in the window and copies it to readback if given.
    virtual bool end_frame(Image* readback) = 0;
    // A picture end_frame() draws over what the window shows, never into what it reads back: the performance display
    // (re/perf.h). Null for none; it has to stay valid until that end_frame().
    void set_overlay(const re::perf::Image* overlay) { overlay_ = overlay; }

    // A texture stretched over the rectangle.
    void draw_quad(int texture, float x, float y, float width, float height) {
        const Vertex a{x, y, 0, 0}, b{x + width, y, 1, 0}, c{x + width, y + height, 1, 1}, d{x, y + height, 0, 1};
        const Vertex triangles[] = {a, b, c, a, c, d};
        draw(texture, triangles, 6);
    }

protected:
    const re::perf::Image* overlay_ = nullptr;
};

// window may be null: frames are then only read back.
std::unique_ptr<Renderer> make_soft_renderer(HWND__* window);
// Draws with the graphics card. Null if that does not work here, the log says why: Direct3D 9 without its DLL or a
// device, OpenGL without a context of version 3.3. The window has to outlive it.
// emulated: also with an OpenGL driver that draws on the processor, many times slower than the software renderer.
// Direct3D takes what there is.
std::unique_ptr<Renderer> make_card_renderer(HWND__* window, bool emulated = true);
// What make_card_renderer() draws with, as roborumble.ini and -renderer name it and as players read it.
#ifdef _WIN32
constexpr const char *kCardName = "d3d9", *kCardLabel = "Direct3D 9";
#else
constexpr const char *kCardName = "opengl", *kCardLabel = "OpenGL";
#endif

}  // namespace rr
