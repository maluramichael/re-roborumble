#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "gfx/gamma.h"
#include "gfx/renderer.h"
#include "platform/window.h"
#include "re/perf.h"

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

// Number i of a row of texels that repeats.
int wrap(int i, int size) {
    if ((size & (size - 1)) == 0) return i & (size - 1);
    i %= size;
    return i < 0 ? i + size : i;
}

// Without std::floor, which is a call in a 32 bit build.
int whole_below(double at) {
    const int i = static_cast<int>(at);
    return i - (at < i);
}

// Where t lies in a row of texels.
double texels_at(double t, int size) {
    return static_cast<float>(t) * static_cast<double>(size) + kTexelNudge;
}

// The column or row of the texel at t.
int texel_at(double t, int size) {
    return wrap(whole_below(texels_at(t, size)), size);
}

// The two texels whose middles lie around t, and how far it is from the first to the second, in 256 steps as a graphics
// card counts them.
struct Between {
    int first, second;
    uint32_t share;
};
Between between(double t, int size) {
    const int at = whole_below((texels_at(t, size) - 0.5) * 256 + 0.5);
    const int first = whole_below(at / 256.0);
    return {wrap(first, size), wrap(first + 1, size), static_cast<uint32_t>(at - first * 256)};
}

// Narrows the columns [from, to), counted from the left of the box, to those where an edge function is not below zero.
// w is its value at column 0, step what it grows by from one column to the next.
void narrow(int& from, int& to, int64_t w, int64_t step) {
    if (step > 0) {
        // The first column not before the edge. Divided as doubles: a 64 bit division is a call in a 32 bit build,
        // and both numbers are far too small for the rounding to cross a whole number.
        if (w >= 0) return;
        const double at = static_cast<double>(-w) / static_cast<double>(step);
        if (at >= to) {
            from = to;
        } else if (at > from) {
            from = static_cast<int>(at);
            from += from < at;
        }
    } else if (w < 0) {
        to = from;
    } else if (step < 0) {
        const double last = static_cast<double>(w) / static_cast<double>(-step);
        if (last < to) to = static_cast<int>(last) + 1;
    }
}

// A coordinate on the grid of snap(), in its steps.
int64_t fixed(float v) {
    const float at = v * kSub + 0.5f;
    const int i = static_cast<int>(at);
    return i - (at < i);
}

class SoftRenderer final : public Renderer {
public:
    explicit SoftRenderer(HWND__* window) : window_(window) {}

    const char* name() const override { return "gdi"; }

    int add_texture(const Image& image) override {
        textures_.push_back(image);
        return static_cast<int>(textures_.size()) - 1;
    }

    size_t texture_count() const override { return textures_.size(); }
    void drop_textures(size_t keep) override { textures_.resize(keep); }

    void update_texture(int texture, const Image& image) override { textures_[texture] = image; }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        frame_.width = width;
        frame_.height = height;
        frame_.pixels.assign(static_cast<size_t>(width) * height, clear | 0xFF000000u);
        depth_.assign(frame_.pixels.size(), 0.0f);
        blend_ = Blend::kCover;
        filtering_ = false;
        return true;
    }

    void set_blend(Blend blend) override { blend_ = blend; }
    void set_filtering(bool on) override { filtering_ = on; }
    void set_gamma(float gamma) override {
        if (gamma != gamma_.value()) gamma_ = Gamma(gamma);
    }

    void clear_depth() override { depth_.assign(depth_.size(), 0.0f); }

    void draw(int texture, const Vertex* vertices, int count) override {
        const Image& image = textures_[texture];
        for (int i = 0; i + 2 < count; i += 3) triangle(image, vertices + i, false, false);
    }

    void draw_glow(int texture, const Vertex* vertices, int count, bool lit) override {
        const Image& image = textures_[texture];
        for (int i = 0; i + 2 < count; i += 3) triangle(image, vertices + i, true, lit);
    }

    bool end_frame(Image* readback) override {
        if (readback) *readback = frame_;
        // Into the frame itself: it is read back above and begun anew by the next begin_frame().
        if (overlay_) re::perf::blend(*overlay_, frame_.pixels.data(), frame_.width, frame_.height, frame_.width);
        if (window_) show_pixels(window_, frame_);
        return true;
    }

private:
    void triangle(const Image& image, const Vertex* in, bool glow, bool shaded) {
        Point p[3];
        for (int i = 0; i < 3; ++i) {
            const double z = in[i].depth > 0 ? 0.5 * kNearDepth / in[i].depth : 0.75;  // depth_value, in double
            const uint32_t light = in[i].light;
            p[i] = {fixed(in[i].x),
                    fixed(in[i].y),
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
        const uint32_t all = in[0].light & in[1].light & in[2].light & 0xFFFFFF;
        const bool lit = (!glow || shaded) && all != 0xFFFFFF;
        const bool flat = ((in[0].light | in[1].light | in[2].light) & 0xFFFFFF) == all;
        // What the edge functions grow by from one column to the next.
        const int64_t s0 = (p[1].y - p[2].y) * kSub, s1 = (p[2].y - p[0].y) * kSub, s2 = (p[0].y - p[1].y) * kSub;
        const double whole = static_cast<double>(area);
        const int64_t cx = static_cast<int64_t>(left) * kSub + kSub / 2;
        // Locals, so that writing a pixel does not make the compiler read them again.
        const uint32_t* const texels = image.pixels.data();
        const int wide = image.width, high = image.height;
        const Blend blend = blend_;
        const bool filtering = filtering_ && !glow, brighter = gamma_.changes();
        const auto texel_of = [&](int column, int line) {
            const uint32_t texel = texels[static_cast<size_t>(line) * wide + column];
            return brighter ? gamma_(texel) : texel;
        };
        const double pair = in[0].pair;
        for (int y = top; y < bottom; ++y) {
            const int64_t cy = static_cast<int64_t>(y) * kSub + kSub / 2;
            const int64_t e0 = edge(p[1], p[2], cx, cy), e1 = edge(p[2], p[0], cx, cy), e2 = edge(p[0], p[1], cx, cy);
            int from = 0, to = right - left;
            narrow(from, to, e0 + b0, s0);
            narrow(from, to, e1 + b1, s1);
            narrow(from, to, e2 + b2, s2);
            if (from >= to) continue;
            // Whole numbers far below 2^53: stepping them as doubles is exact.
            double w0 = static_cast<double>(e0 + s0 * from), w1 = static_cast<double>(e1 + s1 * from),
                   w2 = static_cast<double>(e2 + s2 * from);
            const double d0 = static_cast<double>(s0), d1 = static_cast<double>(s1), d2 = static_cast<double>(s2);
            uint32_t* const row = frame_.pixels.data() + static_cast<size_t>(y) * frame_.width;
            float* const depths = depth_.data() + static_cast<size_t>(y) * frame_.width;
            for (int x = left + from; x < left + to; ++x, w0 += d0, w1 += d1, w2 += d2) {
                const double depth = (w0 * p[0].z + w1 * p[1].z + w2 * p[2].z) / whole;
                // Never below zero, so cutting it rounds down.
                const double step = depth * 0xFFFFFF + 0.5;
                const float z = static_cast<float>(static_cast<int>(step));
                if (z < depths[x]) continue;
                // Affine, without perspective correction, as the software renderer of the original maps.
                const double u = (w0 * p[0].u + w1 * p[1].u + w2 * p[2].u) / whole;
                const double v = (w0 * p[0].v + w1 * p[1].v + w2 * p[2].v) / whole - (x % 2 ? 0 : pair);
                uint32_t texel = 0;
                if (filtering) {
                    const Between across = between(u, wide), down = between(v, high);
                    texel = mixed(
                        mixed(texel_of(across.first, down.first), texel_of(across.second, down.first), across.share),
                        mixed(texel_of(across.first, down.second), texel_of(across.second, down.second), across.share),
                        down.share);
                } else {
                    texel = texel_of(texel_at(u, wide), texel_at(v, high));
                }
                // Alpha 0 is a hole (the pointer).
                if (!glow && texel >> 24 == 0) continue;
                if (!glow && blend == Blend::kCover) depths[x] = z;
                if (lit) {
                    // As the pixel shader of Direct3D: texel times light over 255, rounded.
                    const auto mix = [&](int shift, double Point::* channel) {
                        // The same light in all corners needs no blending, and comes out the same.
                        const double light =
                            flat ? p[0].*channel
                                 : (w0 * p[0].*channel + w1 * p[1].*channel + w2 * p[2].*channel) / whole;
                        const double value = static_cast<int>(texel >> shift & 255) * light / 255.0;
                        // Cut through int: to an unsigned number is a call in a 32 bit build.
                        const double up = value + 0.5 + kLightNudge;
                        return static_cast<uint32_t>(static_cast<int>(up)) << shift;
                    };
                    texel = (texel & 0xFF000000u) | mix(16, &Point::r) | mix(8, &Point::g) | mix(0, &Point::b);
                }
                row[x] = glow ? rgb565(row[x] | texel) : over(blend, row[x], texel);
            }
        }
    }

    // `share` of 256 steps on the way from one colour to the other, alpha too.
    static uint32_t mixed(uint32_t from, uint32_t to, uint32_t share) {
        uint32_t out = 0;
        for (int shift = 0; shift < 32; shift += 8)
            out |= ((from >> shift & 255) * (256 - share) + (to >> shift & 255) * share + 128) >> 8 << shift;
        return out;
    }

    static uint32_t over(Blend blend, uint32_t under, uint32_t texel) {
        if (blend == Blend::kCover) return texel;
        uint32_t out = 0xFF000000u;
        for (int shift = 0; shift < 24; shift += 8) {
            const uint32_t below = under >> shift & 255, above = texel >> shift & 255;
            out |= (blend == Blend::kAdd ? std::min(below + above, 255u) : (below * (255 - above) + 127) / 255)
                   << shift;
        }
        return out;
    }

    HWND__* window_;
    Blend blend_ = Blend::kCover;
    bool filtering_ = false;
    Gamma gamma_;
    Image frame_;
    std::vector<float> depth_;  // 24 bit steps, larger is nearer
    std::vector<Image> textures_;
};

}  // namespace

std::unique_ptr<Renderer> make_soft_renderer(HWND__* window) {
    return std::make_unique<SoftRenderer>(window);
}

}  // namespace rr
