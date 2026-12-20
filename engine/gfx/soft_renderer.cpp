#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "gfx/renderer.h"

namespace rr {
namespace {

// Vertex positions in 1/16 pixel, as Direct3D snaps them.
constexpr int kSub = 16;

struct Point {
    int64_t x, y;
    double u, v, z;  // z is the depth buffer value
    double r, g, b;  // light
};

int64_t edge(const Point& a, const Point& b, int64_t x, int64_t y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

// A pixel exactly on an edge belongs to the triangle only if that is its top or a left edge.
int64_t bias(const Point& a, const Point& b) {
    return (b.y == a.y && b.x > a.x) || b.y < a.y ? 0 : -1;
}

int wrap(double t, int size) {
    const int i = static_cast<int>(std::floor(static_cast<float>(t) * static_cast<double>(size) + kTexelNudge)) % size;
    return i < 0 ? i + size : i;
}

class SoftRenderer final : public Renderer {
public:
    explicit SoftRenderer(HWND window) : window_(window) {}

    const char* name() const override { return "gdi"; }

    int add_texture(const Image& image) override {
        textures_.push_back(image);
        return static_cast<int>(textures_.size()) - 1;
    }

    void update_texture(int texture, const Image& image) override { textures_[texture] = image; }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        frame_.width = width;
        frame_.height = height;
        frame_.pixels.assign(static_cast<size_t>(width) * height, clear | 0xFF000000u);
        depth_.assign(frame_.pixels.size(), 0.0f);
        adding_ = false;
        return true;
    }

    void set_adding(bool on) override { adding_ = on; }

    void clear_depth() override { depth_.assign(depth_.size(), 0.0f); }

    void draw(int texture, const Vertex* vertices, int count) override {
        const Image& image = textures_[texture];
        for (int i = 0; i + 2 < count; i += 3) triangle(image, vertices + i, false);
    }

    void draw_glow(int texture, const Vertex* vertices, int count) override {
        const Image& image = textures_[texture];
        for (int i = 0; i + 2 < count; i += 3) triangle(image, vertices + i, true);
    }

    bool end_frame(Image* readback) override {
        if (window_) {
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(info.bmiHeader);
            info.bmiHeader.biWidth = frame_.width;
            info.bmiHeader.biHeight = -frame_.height;  // top down
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            const HDC dc = GetDC(window_);
            SetDIBitsToDevice(dc, 0, 0, frame_.width, frame_.height, 0, 0, 0, frame_.height, frame_.pixels.data(),
                              &info, DIB_RGB_COLORS);
            ReleaseDC(window_, dc);
        }
        if (readback) *readback = frame_;
        return true;
    }

private:
    void triangle(const Image& image, const Vertex* in, bool glow) {
        Point p[3];
        for (int i = 0; i < 3; ++i) {
            const double z = in[i].depth > 0 ? 0.5 * kNearDepth / in[i].depth : 0.75;  // depth_value, in double
            const uint32_t light = in[i].light;
            p[i] = {std::llround(snap(in[i].x) * kSub),
                    std::llround(snap(in[i].y) * kSub),
                    in[i].u,
                    in[i].v,
                    z,
                    static_cast<double>(light >> 16 & 255),
                    static_cast<double>(light >> 8 & 255),
                    static_cast<double>(light & 255)};
        }
        int64_t area = edge(p[0], p[1], p[2].x, p[2].y);
        if (area == 0) return;
        if (area < 0) {
            std::swap(p[1], p[2]);
            area = -area;
        }
        const auto clip = [](int64_t v, int limit) {
            return static_cast<int>(std::min<int64_t>(std::max<int64_t>(v / kSub, 0), limit));
        };
        // The first pixel whose centre is not before the lowest corner, and the one after the last one not behind the
        // highest.
        const int left = clip(std::min({p[0].x, p[1].x, p[2].x}) + kSub / 2 - 1, frame_.width);
        const int right = clip(std::max({p[0].x, p[1].x, p[2].x}) + kSub / 2, frame_.width);
        const int top = clip(std::min({p[0].y, p[1].y, p[2].y}) + kSub / 2 - 1, frame_.height);
        const int bottom = clip(std::max({p[0].y, p[1].y, p[2].y}) + kSub / 2, frame_.height);
        const int64_t b0 = bias(p[1], p[2]), b1 = bias(p[2], p[0]), b2 = bias(p[0], p[1]);
        const bool lit = !glow && (in[0].light & in[1].light & in[2].light & 0xFFFFFF) != 0xFFFFFF;
        // ponytail: every edge for every pixel of the bounding box; step incrementally when maps get slow.
        for (int y = top; y < bottom; ++y) {
            const int64_t cy = static_cast<int64_t>(y) * kSub + kSub / 2;
            for (int x = left; x < right; ++x) {
                const int64_t cx = static_cast<int64_t>(x) * kSub + kSub / 2;
                const int64_t w0 = edge(p[1], p[2], cx, cy);
                const int64_t w1 = edge(p[2], p[0], cx, cy);
                const int64_t w2 = edge(p[0], p[1], cx, cy);
                if (w0 + b0 < 0 || w1 + b1 < 0 || w2 + b2 < 0) continue;
                const size_t at = static_cast<size_t>(y) * frame_.width + x;
                const double depth = (w0 * p[0].z + w1 * p[1].z + w2 * p[2].z) / area;
                const float z = static_cast<float>(std::floor(depth * 0xFFFFFF + 0.5));
                if (z < depth_[at]) continue;
                // Affine, without perspective correction, as the software renderer of the original maps.
                const double u = (w0 * p[0].u + w1 * p[1].u + w2 * p[2].u) / area;
                const double v = (w0 * p[0].v + w1 * p[1].v + w2 * p[2].v) / area - (x % 2 ? 0 : in[0].pair);
                uint32_t texel =
                    image.pixels[static_cast<size_t>(wrap(v, image.height)) * image.width + wrap(u, image.width)];
                // Alpha 0 is a hole (the pointer).
                if (!glow && texel >> 24 == 0) continue;
                if (!glow && !adding_) depth_[at] = z;
                if (lit) {
                    // As the pixel shader of Direct3D: texel times light over 255, rounded.
                    const auto mix = [&](int shift, double Point::* channel) {
                        const double light = (w0 * p[0].*channel + w1 * p[1].*channel + w2 * p[2].*channel) / area;
                        const double value = (texel >> shift & 255) * light / 255.0;
                        return static_cast<uint32_t>(value + 0.5 + kLightNudge) << shift;
                    };
                    texel = (texel & 0xFF000000u) | mix(16, &Point::r) | mix(8, &Point::g) | mix(0, &Point::b);
                }
                frame_.pixels[at] = glow      ? rgb565(frame_.pixels[at] | texel)
                                    : adding_ ? add(frame_.pixels[at], texel)
                                              : texel;
            }
        }
    }

    static uint32_t add(uint32_t under, uint32_t over) {
        uint32_t sum = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8)
            sum |= std::min<uint32_t>((under >> shift & 255) + (over >> shift & 255), 255) << shift;
        return sum;
    }

    HWND window_;
    bool adding_ = false;
    Image frame_;
    std::vector<float> depth_;  // 24 bit steps, larger is nearer
    std::vector<Image> textures_;
};

}  // namespace

std::unique_ptr<Renderer> make_soft_renderer(HWND__* window) {
    return std::make_unique<SoftRenderer>(window);
}

}  // namespace rr
