// OpenGL 3.3 core, for macOS and Linux. Rows and corners go to the card as they are, one shader fills the pixels with
// the whole numbers of the software renderer. The frame is an object of its own, so a hidden window draws too.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "gfx/gamma.h"
#include "gfx/gl_overlay.h"
#include "gfx/glow_runs.h"
#include "gfx/renderer.h"
#include "platform/window.h"
#include "re/gl/api.h"
#include "re/gl/frame.h"
#include "re/gl/program.h"
#include "re/gl/stream_buffer.h"
#include "re/log.h"

namespace rr {
namespace {

using namespace re::gl;

// The numbers of renderer.h, for the shaders.
std::string constants() {
    return "const float kTexelNudge = " + std::to_string(kTexelNudge) +
           ";\nconst float kNearDepth = " + std::to_string(kNearDepth) + ";\n";
}

// depth_value(): the vertex shaders hand on what the depth buffer takes.
constexpr const char* kDepthValue = R"(
float depth_value(float depth) {
    return depth > 0.0 ? 0.5 * kNearDepth * (1.0 / depth) : 0.75;
}
)";

// A Row an instance, its corners a strip of two triangles.
constexpr const char* kRowVertex = R"(
layout(location = 0) in ivec3 place;  // y, from, to
layout(location = 1) in vec3 first;   // u, v, depth
layout(location = 2) in uint first_light;
layout(location = 3) in vec3 last;
layout(location = 4) in uint last_light;
layout(location = 5) in float pair;
uniform vec2 size;
flat out ivec2 columns;
flat out vec3 from, to;
flat out uint from_light, to_light;
flat out float even;
void main() {
    vec2 at = vec2((gl_VertexID & 1) == 0 ? place.y : place.z, place.x + (gl_VertexID >> 1));
    gl_Position = vec4(at / size * 2.0 - 1.0, 0.0, 1.0);
    columns = place.yz;
    from = vec3(first.xy, depth_value(first.z));
    to = vec3(last.xy, depth_value(last.z));
    from_light = first_light;
    to_light = last_light;
    even = pair;
}
)";

// What a pixel of a row has. The light is blended and multiplied in whole numbers: the software renderer has the same
// fraction and cuts it just above one half (kLightNudge). It fits 32 bits up to a row of 8192 pixels.
constexpr const char* kRowPixel = R"(
flat in ivec2 columns;
flat in vec3 from, to;
flat in uint from_light, to_light;
flat in float even;
int whole() { return 2 * (columns.y - columns.x); }
int share() { return 2 * (int(gl_FragCoord.x) - columns.x) + 1; }
vec3 place() { return from + (to - from) * (float(share()) / float(whole())); }
float pair() { return even; }
uint lit(uint texel, int shift) {
    uint light = (from_light >> shift & 255u) * uint(whole() - share()) + (to_light >> shift & 255u) * uint(share());
    uint value = (texel >> shift & 255u) * light, one = 255u * uint(whole());
    uint cut = value / one;
    return cut + (((value - cut * one) << 10) >= 511u * one ? 1u : 0u);
}
)";

constexpr const char* kCornerVertex = R"(
layout(location = 0) in vec4 corner;  // x, y, u, v
layout(location = 1) in float depth;
layout(location = 2) in uint colour;
layout(location = 3) in float pair;
uniform vec2 size;
out vec3 at;
out vec3 light;
flat out float even;
void main() {
    gl_Position = vec4(corner.xy / size * 2.0 - 1.0, 0.0, 1.0);
    at = vec3(corner.zw, depth_value(depth));
    light = vec3(colour >> 16 & 255u, colour >> 8 & 255u, colour & 255u);
    even = pair;
}
)";

constexpr const char* kCornerPixel = R"(
in vec3 at;
in vec3 light;
flat in float even;
vec3 place() { return at; }
float pair() { return even; }
uint lit(uint texel, int shift) {
    float value = float(texel >> shift & 255u) * light[2 - shift / 8] / 255.0;
    return uint(value + 0.5 + 1.0 / 1024.0);
}
)";

// Behind place(), pair() and lit() of the shape: SoftRenderer::span().
constexpr const char* kPixel = R"(
uniform usampler2D image;  // a texel is 0xAARRGGBB
uniform usampler2D table;  // of the gamma, for each value of a channel
uniform sampler2D below;   // a copy of the frame, for the glow
uniform bool brighter, filtering, glow, dark;  // dark: a glow without light
layout(location = 0) out vec4 colour;

int wrap(int i, int size) {
    i %= size;
    return i < 0 ? i + size : i;
}
uint texel_of(int column, int line) {
    ivec2 size = textureSize(image, 0);
    uint texel = texelFetch(image, ivec2(wrap(column, size.x), wrap(line, size.y)), 0).r;
    if (!brighter) return texel;
    uint red = texelFetch(table, ivec2(texel >> 16 & 255u, 0), 0).r;
    uint green = texelFetch(table, ivec2(texel >> 8 & 255u, 0), 0).r;
    uint blue = texelFetch(table, ivec2(texel & 255u, 0), 0).r;
    return (texel & 0xFF000000u) | red << 16 | green << 8 | blue;
}
uint mixed(uint a, uint b, uint share) {
    uint result = 0u;
    for (int shift = 0; shift < 32; shift += 8)
        result |= ((a >> shift & 255u) * (256u - share) + (b >> shift & 255u) * share + 128u) >> 8 << shift;
    return result;
}
uint blended(vec2 texels) {
    ivec2 at = ivec2(floor((texels - 0.5) * 256.0 + 0.5));
    ivec2 first = at >> 8;
    uvec2 share = uvec2(at & 255);
    return mixed(mixed(texel_of(first.x, first.y), texel_of(first.x + 1, first.y), share.x),
                 mixed(texel_of(first.x, first.y + 1), texel_of(first.x + 1, first.y + 1), share.x), share.y);
}
void main() {
    vec3 here = place();
    gl_FragDepth = floor(here.z * 16777215.0 + 0.5) / 16777215.0;
    if ((int(gl_FragCoord.x) & 1) == 0) here.y -= pair();
    vec2 texels = here.xy * vec2(textureSize(image, 0)) + kTexelNudge;
    uint texel = filtering && !glow ? blended(texels) : texel_of(int(floor(texels.x)), int(floor(texels.y)));
    if (!glow && texel >> 24 == 0u) discard;
    if (!dark) texel = (texel & 0xFF000000u) | lit(texel, 16) << 16 | lit(texel, 8) << 8 | lit(texel, 0);
    if (glow) {
        uvec3 under = uvec3(texelFetch(below, ivec2(gl_FragCoord.xy), 0).rgb * 255.0 + 0.5);
        texel |= under.r << 16 | under.g << 8 | under.b;
        texel = (texel & 0xFFF8FCF8u) | (texel >> 5 & 0x070007u) | (texel >> 6 & 0x000300u);  // rgb565()
    }
    colour = vec4(texel >> 16 & 255u, texel >> 8 & 255u, texel & 255u, texel >> 24) / 255.0;
}
)";

// Where the shaders look for their textures.
constexpr GLint kImageUnit = 0, kTableUnit = 1, kBelowUnit = 2;

const void* offset(size_t bytes) {
    return reinterpret_cast<const void*>(bytes);  // NOLINT(performance-no-int-to-ptr): how OpenGL takes it
}

class Texture {
public:
    explicit Texture(const Api& api) : gl_(&api) { gl_->glGenTextures(1, &id_); }
    ~Texture() {
        if (id_) gl_->glDeleteTextures(1, &id_);
    }
    Texture(Texture&& other) noexcept : gl_(other.gl_), id_(std::exchange(other.id_, 0)) {}
    Texture& operator=(Texture&& other) noexcept {
        std::swap(gl_, other.gl_);
        std::swap(id_, other.id_);
        return *this;
    }
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    void bind(GLint unit) const {
        gl_->glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        gl_->glBindTexture(GL_TEXTURE_2D, id_);
    }
    // New memory for it; it stays bound to the unit.
    void fill(GLint unit, GLenum internal, int width, int height, GLenum format, GLenum type, const void* pixels) {
        bind(unit);
        // Whole numbers are not blended by the sampler, a texture without this has no picture.
        gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gl_->glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internal), width, height, 0, format, type, pixels);
    }

private:
    const Api* gl_;
    GLuint id_ = 0;
};

// One of the two shapes the frame is made of: its program and where a corner or a row has what the program reads.
class Shape {
public:
    Shape(const Api& api, const std::string& name, const char* vertex, const char* pixel)
        : gl_(api), program_(api, name, constants() + kDepthValue + vertex, constants() + pixel + kPixel) {
        gl_.glGenVertexArrays(1, &array_);
        program_.use();
        gl_.glUniform1i(program_.uniform("image"), kImageUnit);
        gl_.glUniform1i(program_.uniform("table"), kTableUnit);
        gl_.glUniform1i(program_.uniform("below"), kBelowUnit);
    }
    ~Shape() { gl_.glDeleteVertexArrays(1, &array_); }
    Shape(const Shape&) = delete;
    Shape& operator=(const Shape&) = delete;

    void begin_frame(int width, int height, bool brighter) {
        program_.use();
        gl_.glUniform2f(size_, static_cast<float>(width), static_cast<float>(height));
        gl_.glUniform1i(brighter_, brighter);
        set(false, false, false);
    }
    void use(const StreamBuffer& from) const {
        program_.use();
        gl_.glBindVertexArray(array_);
        gl_.glBindBuffer(GL_ARRAY_BUFFER, from.id());
    }
    // For the program in use.
    void set_brighter(bool on) const { gl_.glUniform1i(brighter_, on); }
    void set(bool filtering, bool glow, bool dark) {
        if (filtering != filtering_) gl_.glUniform1i(filtering_at_, filtering);
        if (glow != glow_) gl_.glUniform1i(glow_at_, glow);
        if (dark != dark_) gl_.glUniform1i(dark_at_, dark);
        filtering_ = filtering, glow_ = glow, dark_ = dark;
    }
    void numbers(GLuint at, GLint count, size_t stride, size_t from, GLuint every = 0) const {
        gl_.glEnableVertexAttribArray(at);
        gl_.glVertexAttribPointer(at, count, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride), offset(from));
        gl_.glVertexAttribDivisor(at, every);
    }
    void whole_numbers(GLuint at, GLint count, GLenum type, size_t stride, size_t from, GLuint every = 0) const {
        gl_.glEnableVertexAttribArray(at);
        gl_.glVertexAttribIPointer(at, count, type, static_cast<GLsizei>(stride), offset(from));
        gl_.glVertexAttribDivisor(at, every);
    }

private:
    const Api& gl_;
    Program program_;
    GLuint array_ = 0;
    GLint size_ = program_.uniform("size"), brighter_ = program_.uniform("brighter"),
          filtering_at_ = program_.uniform("filtering"), glow_at_ = program_.uniform("glow"),
          dark_at_ = program_.uniform("dark");
    bool filtering_ = false, glow_ = false, dark_ = false;  // as in the program, which begins with zeros
};

class GlRenderer final : public Renderer {
public:
    // Throws std::runtime_error.
    explicit GlRenderer(re::sdl::Window& window) : window_(window) {
        set_table();
        size_below(1, 1);  // a sampler without a texture makes drivers complain
    }
    ~GlRenderer() override { window_.make_current(); }
    GlRenderer(const GlRenderer&) = delete;
    GlRenderer& operator=(const GlRenderer&) = delete;

    const char* name() const override { return kCardName; }

    int add_texture(const Image& image) override {
        window_.make_current();
        textures_.emplace_back(gl_);
        const int id = static_cast<int>(textures_.size()) - 1;
        update_texture(id, image);
        return id;
    }
    size_t texture_count() const override { return textures_.size(); }
    void drop_textures(size_t keep) override {
        window_.make_current();
        while (textures_.size() > keep) textures_.pop_back();
    }
    void update_texture(int texture, const Image& image) override {
        window_.make_current();
        textures_[texture].fill(kImageUnit, GL_R32UI, image.width, image.height, GL_RED_INTEGER, GL_UNSIGNED_INT,
                                image.pixels.data());
    }
    void set_gamma(float gamma) override {
        if (gamma == gamma_.value()) return;
        gamma_ = Gamma(gamma);
        window_.make_current();
        set_table();
        for (const Shape* shape : {&rows_, &corners_}) {
            shape->use(stream_);
            shape->set_brighter(gamma_.changes());
        }
    }

    bool begin_frame(int width, int height, uint32_t clear) override {
        if (width <= 0 || height <= 0) return false;
        window_.make_current();
        frame_.resize(width, height);
        frame_.bind();
        gl_.glDisable(GL_CULL_FACE);
        gl_.glEnable(GL_DEPTH_TEST);
        gl_.glDepthFunc(GL_GEQUAL);
        gl_.glDepthMask(GL_TRUE);
        const auto channel = [clear](int shift) { return static_cast<float>(clear >> shift & 255) / 255; };
        gl_.glClearColor(channel(16), channel(8), channel(0), 1);
        gl_.glClearDepth(0);
        gl_.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        table_.bind(kTableUnit);
        below_.bind(kBelowUnit);
        for (Shape* shape : {&rows_, &corners_}) shape->begin_frame(width, height, gamma_.changes());
        set_blend(Blend::kCover);
        filtering_ = false;
        return true;
    }
    void clear_depth() override {
        gl_.glDepthMask(GL_TRUE);
        gl_.glClear(GL_DEPTH_BUFFER_BIT);
        gl_.glDepthMask(blend_ == Blend::kCover ? GL_TRUE : GL_FALSE);
    }
    void set_blend(Blend blend) override {
        blend_ = blend;
        gl_.glDepthMask(blend == Blend::kCover ? GL_TRUE : GL_FALSE);
        if (blend == Blend::kCover) return gl_.glDisable(GL_BLEND);
        gl_.glEnable(GL_BLEND);
        if (blend == Blend::kAdd)
            gl_.glBlendFunc(GL_ONE, GL_ONE);
        else
            gl_.glBlendFunc(GL_ZERO, GL_ONE_MINUS_SRC_COLOR);
    }
    void set_filtering(bool on) override { filtering_ = on; }

    void draw(int texture, const Vertex* vertices, int count) override {
        count -= count % 3;
        if (count <= 0) return;
        take_corners(vertices, count);
        corners_.set(filtering_, false, false);
        textures_[texture].bind(kImageUnit);
        gl_.glDrawArrays(GL_TRIANGLES, 0, count);
    }

    void draw_rows(int texture, const Row* rows, int count) override {
        if (count <= 0) return;
        constexpr size_t kStride = sizeof(Row);
        const size_t at = stream_.append(rows, static_cast<size_t>(count) * kStride, kStride);
        rows_.use(stream_);
        static_assert(offsetof(Row, from) == offsetof(Row, y) + 4 && offsetof(Row, to) == offsetof(Row, y) + 8);
        rows_.whole_numbers(0, 3, GL_INT, kStride, at + offsetof(Row, y), 1);
        rows_.numbers(1, 3, kStride, at + offsetof(Row, first), 1);
        rows_.whole_numbers(2, 1, GL_UNSIGNED_INT, kStride, at + offsetof(Row, first) + offsetof(Row::End, light), 1);
        rows_.numbers(3, 3, kStride, at + offsetof(Row, last), 1);
        rows_.whole_numbers(4, 1, GL_UNSIGNED_INT, kStride, at + offsetof(Row, last) + offsetof(Row::End, light), 1);
        rows_.numbers(5, 1, kStride, at + offsetof(Row, pair), 1);
        rows_.set(filtering_, false, false);
        textures_[texture].bind(kImageUnit);
        gl_.glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
    }

    void draw_glow(int texture, const Vertex* vertices, int count, bool lit) override {
        count -= count % 3;
        if (count <= 0) return;
        take_corners(vertices, count);
        corners_.set(false, true, !lit);
        if (below_width_ != frame_.width() || below_height_ != frame_.height())
            size_below(frame_.width(), frame_.height());
        textures_[texture].bind(kImageUnit);
        gl_.glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(kBelowUnit));
        gl_.glDisable(GL_BLEND);
        gl_.glDepthMask(GL_FALSE);
        for (int first = 0; first < count;) {
            const GlowRun run = glow_run(batch_.data(), first, count, frame_.width(), frame_.height());
            first = run.end;
            if (run.empty()) continue;
            gl_.glCopyTexSubImage2D(GL_TEXTURE_2D, 0, run.left, run.top, run.left, run.top, run.right - run.left,
                                    run.bottom - run.top);
            gl_.glDrawArrays(GL_TRIANGLES, run.first, run.end - run.first);
        }
        set_blend(blend_);
    }

    bool end_frame(Image* readback) override {
        if (readback) {
            *readback = {frame_.width(), frame_.height(), frame_.read()};
            for (uint32_t& pixel : readback->pixels) pixel |= 0xFF000000u;
            if (const GLenum error = gl_.glGetError(); error != GL_NO_ERROR) {
                re::log_line("OpenGL: error 0x%04X in a frame", error);
                return false;
            }
        }
        if (overlay_) over_.draw(*overlay_, frame_.width(), frame_.height());
        frame_.show(window_);
        // Unseen nothing is shown, which would send the frame to the card.
        if (window_.background()) gl_.glFlush();
        return true;
    }

private:
    void size_below(int width, int height) {
        below_width_ = width, below_height_ = height;
        below_.fill(kBelowUnit, GL_RGBA8, width, height, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, nullptr);
    }

    void set_table() {
        std::vector<uint8_t> values(256);
        for (uint32_t i = 0; i < values.size(); ++i) values[i] = static_cast<uint8_t>(gamma_(i) & 255);
        table_.fill(kTableUnit, GL_R8UI, 256, 1, GL_RED_INTEGER, GL_UNSIGNED_BYTE, values.data());
    }

    // The corners on the grid of snap(), ready to be drawn from number 0 on.
    void take_corners(const Vertex* vertices, int count) {
        batch_.assign(vertices, vertices + count);
        for (Vertex& corner : batch_) corner.x = snap(corner.x), corner.y = snap(corner.y);
        constexpr size_t kStride = sizeof(Vertex);
        const size_t at = stream_.append(batch_.data(), batch_.size() * kStride, kStride);
        corners_.use(stream_);
        static_assert(offsetof(Vertex, x) == 0 && offsetof(Vertex, v) == 12);
        corners_.numbers(0, 4, kStride, at);
        corners_.numbers(1, 1, kStride, at + offsetof(Vertex, depth));
        corners_.whole_numbers(2, 1, GL_UNSIGNED_INT, kStride, at + offsetof(Vertex, light));
        corners_.numbers(3, 1, kStride, at + offsetof(Vertex, pair));
    }

    re::sdl::Window& window_;
    const Api gl_;
    Frame frame_{gl_, 1, 1};
    StreamBuffer stream_{gl_, size_t{16} << 20};  // two or three frames of a mission
    Shape rows_{gl_, "rows", kRowVertex, kRowPixel}, corners_{gl_, "corners", kCornerVertex, kCornerPixel};
    GlOverlay over_{gl_};
    Texture table_{gl_}, below_{gl_};
    int below_width_ = 0, below_height_ = 0;
    std::vector<Texture> textures_;
    std::vector<Vertex> batch_;
    Gamma gamma_;
    Blend blend_ = Blend::kCover;
    bool filtering_ = false;
};

// The drivers of Mesa that draw on the processor. Throws std::runtime_error for one of them.
void refuse_emulation(re::sdl::Window& window) {
    window.make_current();
    const Api gl;
    const std::string card = reinterpret_cast<const char*>(gl.glGetString(GL_RENDERER));
    for (const char* name : {"llvmpipe", "softpipe"})
        if (card.find(name) != std::string::npos) throw std::runtime_error("no graphics card, only " + card);
}

}  // namespace

std::unique_ptr<Renderer> make_card_renderer(Window* window, bool emulated) {
    if (!window) return nullptr;
    try {
        if (!window->shown()) window->open(true);  // background mode
        if (!window->shown()->gl_context()) return nullptr;
        if (!emulated) refuse_emulation(*window->shown());
        return std::make_unique<GlRenderer>(*window->shown());
    } catch (const std::exception& error) {
        re::log_line("OpenGL cannot be used: %s", error.what());
    }
    // The software renderer needs a window that takes its pixels.
    if (window->shown() && !window->shown()->background()) window->open(false);
    return nullptr;
}

}  // namespace rr
