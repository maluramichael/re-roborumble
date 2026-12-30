#include "gfx/gl_overlay.h"

#include "re/perf.h"

namespace rr {
namespace {

using namespace re::gl;

constexpr const char* kVertex = R"(
uniform vec4 place;  // left, top, width and height, as parts of the frame
out vec2 at;
void main() {
    at = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    gl_Position = vec4((place.xy + at * place.zw) * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr const char* kFragment = R"(
uniform sampler2D image;
in vec2 at;
layout(location = 0) out vec4 colour;
void main() {
    colour = texture(image, at);
}
)";

}  // namespace

GlOverlay::GlOverlay(const Api& api) : gl_(api), program_(api, "overlay", kVertex, kFragment) {
    gl_.glGenTextures(1, &texture_);
    gl_.glGenVertexArrays(1, &no_corners_);
}

GlOverlay::~GlOverlay() {
    gl_.glDeleteTextures(1, &texture_);
    gl_.glDeleteVertexArrays(1, &no_corners_);
}

void GlOverlay::draw(const re::perf::Image& image, int width, int height) {
    if (!image.pixels || image.width <= 0 || image.height <= 0) return;
    gl_.glActiveTexture(GL_TEXTURE0);
    gl_.glBindTexture(GL_TEXTURE_2D, texture_);
    if (revision_ != image.revision) {
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, static_cast<GLint>(GL_NEAREST));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, static_cast<GLint>(GL_CLAMP_TO_EDGE));
        gl_.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        gl_.glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), image.width, image.height, 0, GL_BGRA,
                         GL_UNSIGNED_INT_8_8_8_8_REV, image.pixels);
        revision_ = image.revision;
    }
    program_.use();
    const auto part = [](int pixels, int of) { return static_cast<float>(pixels) / static_cast<float>(of); };
    gl_.glUniform4f(program_.uniform("place"), part(image.x, width), part(image.y, height),
                    part(image.width * image.scale, width), part(image.height * image.scale, height));
    gl_.glDisable(GL_DEPTH_TEST);
    gl_.glEnable(GL_BLEND);
    gl_.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl_.glBindVertexArray(no_corners_);
    gl_.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

}  // namespace rr
