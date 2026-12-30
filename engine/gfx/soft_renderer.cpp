#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "gfx/gamma.h"
#include "gfx/parallel.h"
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

Point point_at(int64_t x, int64_t y, float u, float v, float depth, uint32_t light) {
    return {x,
            y,
            u,
            v,
            depth > 0 ? 0.5 * kNearDepth / depth : 0.75,  // depth_value, in double
            static_cast<double>(light >> 16 & 255),
            static_cast<double>(light >> 8 & 255),
            static_cast<double>(light & 255)};
}

// Some lines of the frame, which one thread fills, with the rows that lie in them: those of the call number i of
// draw_rows() end at ends[i + 1].
struct Band {
    int top = 0, bottom = 0;
    std::vector<Row> rows;
    std::vector<size_t> ends;
};
constexpr int kBandLines = 32;

// What is drawn waits until the frame is needed: then every band goes through all of it in its order, so the pixels
// are those of one thread that draws at once.
struct Command {
    enum class Kind { kClear, kClearDepth, kRows, kTriangles, kGlow, kLitGlow };
    Kind kind;
    int texture = -1;
    size_t first = 0, end = 0;  // of the corners; first: the number of the call for rows
    Blend blend = Blend::kCover;
    bool filtering = false;
    uint32_t colour = 0;  // of kClear
};

// What the three corners of a triangle have of a run of pixels: `first` of its first one, which grows by `step` from
// one pixel to the next. whole is the sum of the three. All are whole numbers far below 2^53, so a double is exact.
struct Shares {
    std::array<double, 3> first, step;
    double whole;
};

// What a run of pixels is painted with.
struct Paint {
    const Image& image;
    Blend blend;
    bool filtering, glow;
    bool lit, flat;  // whether light changes the texels, and whether it is the same in all corners
    double pair;
};

int64_t edge(const Point& a, const Point& b, int64_t x, int64_t y) {
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

// A pixel exactly on an edge belongs to the triangle only if that is its top or a left edge.
int64_t bias(const Point& a, const Point& b) {
    return (b.y == a.y && b.x > a.x) || b.y < a.y ? 0 : -1;
}

bool power_of_two(int size) {
    return (size & (size - 1)) == 0;
}

// Number i of a row of texels that repeats.
int wrap(int i, int size) {
    if (power_of_two(size)) return i & (size - 1);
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
    void drop_textures(size_t keep) override {
        flush();
        textures_.resize(keep);
    }

    void update_texture(int texture, const Image& image) override {
        // What waits to be drawn with it takes the old pixels.
        if (std::any_of(commands_.begin(), commands_.end(), [&](const Command& c) { return c.texture == texture; }))
            flush();
        textures_[texture] = image;
    }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        frame_.width = width;
        frame_.height = height;
        frame_.pixels.resize(static_cast<size_t>(width) * height);
        depth_.resize(frame_.pixels.size());
        bands_.resize((static_cast<size_t>(height) + kBandLines - 1) / kBandLines);
        for (size_t i = 0; i < bands_.size(); ++i) {
            bands_[i].top = static_cast<int>(i) * kBandLines;
            bands_[i].bottom = std::min(bands_[i].top + kBandLines, height);
        }
        forget_commands();
        Command all{Command::Kind::kClear};
        all.colour = clear | 0xFF000000u;
        commands_.push_back(all);
        blend_ = Blend::kCover;
        filtering_ = false;
        return true;
    }

    void set_blend(Blend blend) override { blend_ = blend; }
    void set_filtering(bool on) override { filtering_ = on; }
    void set_gamma(float gamma) override {
        if (gamma == gamma_.value()) return;
        flush();
        gamma_ = Gamma(gamma);
    }

    void clear_depth() override { commands_.push_back({Command::Kind::kClearDepth}); }

    void draw(int texture, const Vertex* vertices, int count) override {
        add(Command::Kind::kTriangles, texture, vertices, count - count % 3);
    }
    void draw_rows(int texture, const Row* rows, int count) override {
        if (count <= 0) return;
        commands_.push_back({Command::Kind::kRows, texture, row_calls_++, 0, blend_, filtering_});
        for (const Row* row = rows; row != rows + count; ++row)
            if (row->y >= 0 && row->y < frame_.height) bands_[row->y / kBandLines].rows.push_back(*row);
        for (Band& band : bands_) band.ends.push_back(band.rows.size());
    }
    void draw_glow(int texture, const Vertex* vertices, int count, bool lit) override {
        add(lit ? Command::Kind::kLitGlow : Command::Kind::kGlow, texture, vertices, count - count % 3);
    }

    bool end_frame(Image* readback) override {
        flush();
        if (readback) *readback = frame_;
        // Into the frame itself: it is read back above and begun anew by the next begin_frame().
        if (overlay_) re::perf::blend(*overlay_, frame_.pixels.data(), frame_.width, frame_.height, frame_.width);
        if (window_) show_pixels(window_, frame_);
        return true;
    }

private:
    void add(Command::Kind kind, int texture, const Vertex* corners, int count) {
        if (count <= 0) return;
        const size_t first = corners_.size();
        corners_.insert(corners_.end(), corners, corners + count);
        commands_.push_back({kind, texture, first, corners_.size(), blend_, filtering_});
    }

    void forget_commands() {
        commands_.clear();
        corners_.clear();
        row_calls_ = 0;
        for (Band& band : bands_) band.rows.clear(), band.ends.assign(1, 0);
    }

    // Draws what waits.
    void flush() {
        if (commands_.empty()) return;
        std::atomic<size_t> next{0};
        const auto work = [&] {
            for (size_t at; (at = next++) < bands_.size();) fill(bands_[at]);
        };
        {
            const Helpers helpers(bands_.size(), work);
            work();
        }
        forget_commands();
    }

    void fill(const Band& band) {
        const size_t begin = static_cast<size_t>(band.top) * frame_.width;
        const size_t end = static_cast<size_t>(band.bottom) * frame_.width;
        for (const Command& command : commands_) {
            switch (command.kind) {
                case Command::Kind::kClear:
                    std::fill(frame_.pixels.data() + begin, frame_.pixels.data() + end, command.colour);
                    [[fallthrough]];
                case Command::Kind::kClearDepth:
                    std::fill(depth_.data() + begin, depth_.data() + end, 0.0f);
                    break;
                case Command::Kind::kRows:
                    for (size_t i = band.ends[command.first]; i < band.ends[command.first + 1]; ++i)
                        strip(command, band.rows[i]);
                    break;
                default:
                    for (size_t i = command.first; i < command.end; i += 3) triangle(command, &corners_[i], band);
            }
        }
    }

    // A row as the two triangles of its quad: up to the middle, which the slanted side crosses, the lower left one,
    // from there on the upper right one. A corner's share of a pixel is what the edge functions of triangle() give,
    // over 128.
    void strip(const Command& command, const Row& row) {
        const int wide = row.to - row.from, middle = row.from + wide / 2;
        const uint32_t both = row.first.light & row.last.light & 0xFFFFFF;
        const Paint paint{textures_[command.texture],
                          command.blend,
                          command.filtering,
                          false,
                          both != 0xFFFFFF,
                          ((row.first.light | row.last.light) & 0xFFFFFF) == both,
                          row.pair};
        const Point a = point_at(0, 0, row.first.u, row.first.v, row.first.depth, row.first.light);
        const Point b = point_at(0, 0, row.last.u, row.last.v, row.last.depth, row.last.light);
        // Whether quick_span() may draw it.
        const bool quick = paint.blend == Blend::kCover && !paint.filtering && !gamma_.changes() && wide % 512 != 0 &&
                           wide < 8192 && power_of_two(paint.image.width) && power_of_two(paint.image.height);
        const auto draw = [&](int from, int to, const std::array<const Point*, 3>& p, const Shares& at) {
            if (quick)
                quick_span(paint, row.y, from, to, p, at);
            else
                span(paint, row.y, from, to, p, at);
        };
        const double n = wide;
        const int left = std::max(row.from, 0), right = std::min(row.to, frame_.width);
        if (left < middle) {
            const double at = 2.0 * (left - row.from) + 1;
            draw(left, std::min(middle, right), {&a, &b, &a}, {{n, at, n - at}, {0, 2, -2}, 2 * n});
        }
        if (right > middle) {
            const int from = std::max(left, middle);
            const double at = 2.0 * (from - row.from) + 1;
            draw(from, right, {&a, &b, &b}, {{2 * n - at, at - n, n}, {-2, 2, 0}, 2 * n});
        }
    }

    void triangle(const Command& command, const Vertex* in, const Band& band) {
        const bool glow = command.kind != Command::Kind::kTriangles;
        Point p[3];
        for (int i = 0; i < 3; ++i)
            p[i] = point_at(fixed(in[i].x), fixed(in[i].y), in[i].u, in[i].v, in[i].depth, in[i].light);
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
        const int top = std::max(clip(std::min({p[0].y, p[1].y, p[2].y}) + kSub / 2 - 1, frame_.height), band.top);
        const int bottom = std::min(clip(std::max({p[0].y, p[1].y, p[2].y}) + kSub / 2, frame_.height), band.bottom);
        const int64_t b0 = bias(p[1], p[2]), b1 = bias(p[2], p[0]), b2 = bias(p[0], p[1]);
        const uint32_t all = in[0].light & in[1].light & in[2].light & 0xFFFFFF;
        const Paint paint{textures_[command.texture],
                          command.blend,
                          command.filtering && !glow,
                          glow,
                          command.kind != Command::Kind::kGlow && all != 0xFFFFFF,
                          ((in[0].light | in[1].light | in[2].light) & 0xFFFFFF) == all,
                          in[0].pair};
        // What the edge functions grow by from one column to the next.
        const int64_t s0 = (p[1].y - p[2].y) * kSub, s1 = (p[2].y - p[0].y) * kSub, s2 = (p[0].y - p[1].y) * kSub;
        const double whole = static_cast<double>(area);
        const int64_t cx = static_cast<int64_t>(left) * kSub + kSub / 2;
        for (int y = top; y < bottom; ++y) {
            const int64_t cy = static_cast<int64_t>(y) * kSub + kSub / 2;
            const int64_t e0 = edge(p[1], p[2], cx, cy), e1 = edge(p[2], p[0], cx, cy), e2 = edge(p[0], p[1], cx, cy);
            int from = 0, to = right - left;
            narrow(from, to, e0 + b0, s0);
            narrow(from, to, e1 + b1, s1);
            narrow(from, to, e2 + b2, s2);
            if (from >= to) continue;
            const auto real = [](int64_t v) { return static_cast<double>(v); };
            span(paint, y, left + from, left + to, {&p[0], &p[1], &p[2]},
                 {{real(e0 + s0 * from), real(e1 + s1 * from), real(e2 + s2 * from)},
                  {real(s0), real(s1), real(s2)},
                  whole});
        }
    }

    // The pixels of span() for nearly all rows of a mission, with three divisions for each instead of nine.
    // - u and v: the corners of add_rows() are whole steps of 1/65536 texel or halves of them. In a texture whose sides
    //   are powers of two the sums of shares times corner are exact, so they are stepped.
    // - Light: texel times light over 255 is cut to a whole number just above one half. It is a fraction over
    //   255 * whole, which meets that limit only when whole (twice the width of the row) is a multiple of 1024 and
    //   otherwise stays 1e-10 away from it: far more than one product with the inverse is off.
    void quick_span(const Paint& paint, int y, int from, int to, const std::array<const Point*, 3>& p,
                    const Shares& at) {
        const auto sum = [&p](const std::array<double, 3>& shares, double Point::* of) {
            return shares[0] * p[0]->*of + shares[1] * p[1]->*of + shares[2] * p[2]->*of;
        };
        double w0 = at.first[0], w1 = at.first[1], w2 = at.first[2];
        const double d0 = at.step[0], d1 = at.step[1], d2 = at.step[2], whole = at.whole;
        const double z0 = p[0]->z, z1 = p[1]->z, z2 = p[2]->z;
        double u = sum(at.first, &Point::u), v = sum(at.first, &Point::v);
        double red = sum(at.first, &Point::r), green = sum(at.first, &Point::g), blue = sum(at.first, &Point::b);
        const double du = sum(at.step, &Point::u), dv = sum(at.step, &Point::v);
        const double dred = sum(at.step, &Point::r), dgreen = sum(at.step, &Point::g), dblue = sum(at.step, &Point::b);
        const double part = 1 / (255 * whole), pair = paint.pair;
        const uint32_t* const texels = paint.image.pixels.data();
        const int wide = paint.image.width, high = paint.image.height;
        uint32_t* const row = frame_.pixels.data() + static_cast<size_t>(y) * frame_.width;
        float* const depths = depth_.data() + static_cast<size_t>(y) * frame_.width;
        for (int x = from; x < to;
             ++x, w0 += d0, w1 += d1, w2 += d2, u += du, v += dv, red += dred, green += dgreen, blue += dblue) {
            const double step = (w0 * z0 + w1 * z1 + w2 * z2) / whole * 0xFFFFFF + 0.5;  // never below zero
            const float z = static_cast<float>(static_cast<int>(step));
            if (z < depths[x]) continue;
            const int column = whole_below(texels_at(u / whole, wide)) & (wide - 1);
            const int line = whole_below(texels_at(v / whole - (x % 2 ? 0 : pair), high)) & (high - 1);
            const uint32_t texel = texels[static_cast<size_t>(line) * wide + column];
            if (texel >> 24 == 0) continue;
            depths[x] = z;
            const auto mix = [&](int shift, double light) {
                const double value = static_cast<int>(texel >> shift & 255) * light * part;
                return static_cast<uint32_t>(static_cast<int>(value + (0.5 + kLightNudge))) << shift;
            };
            row[x] = (texel & 0xFF000000u) | mix(16, red) | mix(8, green) | mix(0, blue);
        }
    }

    // The pixels [from, to) of a line.
    void span(const Paint& paint, int y, int from, int to, const std::array<const Point*, 3>& p, const Shares& at) {
        // Locals, so that writing a pixel does not make the compiler read them again.
        const Point p0 = *p[0], p1 = *p[1], p2 = *p[2];
        double w0 = at.first[0], w1 = at.first[1], w2 = at.first[2];
        const double d0 = at.step[0], d1 = at.step[1], d2 = at.step[2], whole = at.whole;
        const uint32_t* const texels = paint.image.pixels.data();
        const int wide = paint.image.width, high = paint.image.height;
        const Blend blend = paint.blend;
        const bool filtering = paint.filtering, glow = paint.glow, lit = paint.lit, flat = paint.flat;
        const bool brighter = gamma_.changes();
        const double pair = paint.pair;
        const auto texel_of = [&](int column, int line) {
            const uint32_t texel = texels[static_cast<size_t>(line) * wide + column];
            return brighter ? gamma_(texel) : texel;
        };
        uint32_t* const row = frame_.pixels.data() + static_cast<size_t>(y) * frame_.width;
        float* const depths = depth_.data() + static_cast<size_t>(y) * frame_.width;
        for (int x = from; x < to; ++x, w0 += d0, w1 += d1, w2 += d2) {
            const double depth = (w0 * p0.z + w1 * p1.z + w2 * p2.z) / whole;
            // Never below zero, so cutting it rounds down.
            const double step = depth * 0xFFFFFF + 0.5;
            const float z = static_cast<float>(static_cast<int>(step));
            if (z < depths[x]) continue;
            // Affine, without perspective correction, as the software renderer of the original maps.
            const double u = (w0 * p0.u + w1 * p1.u + w2 * p2.u) / whole;
            const double v = (w0 * p0.v + w1 * p1.v + w2 * p2.v) / whole - (x % 2 ? 0 : pair);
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
                        flat ? p0.*channel : (w0 * p0.*channel + w1 * p1.*channel + w2 * p2.*channel) / whole;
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
    std::vector<Command> commands_;  // what waits to be drawn, with its corners and the rows in the bands
    std::vector<Vertex> corners_;
    std::vector<Band> bands_;
    size_t row_calls_ = 0;
};

}  // namespace

std::unique_ptr<Renderer> make_soft_renderer(HWND__* window) {
    return std::make_unique<SoftRenderer>(window);
}

}  // namespace rr
