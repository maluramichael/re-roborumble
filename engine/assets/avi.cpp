#include "assets/avi.h"

#include <cstring>
#include <stdexcept>
#include <utility>

namespace rr {
namespace {

constexpr int kMaxTiming = 10000000;  // of rate and scale, so that they can be multiplied by the ticks of a second
constexpr int kMaxSampleRate = 192000;

uint32_t u32(const uint8_t* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24;
}
int u16(const uint8_t* p) {
    return p[0] | p[1] << 8;
}
bool is(const uint8_t* p, const char* tag) {
    return std::memcmp(p, tag, 4) == 0;
}

// The chunks in [at, end), lists included. A length past the end of its list ends the walk.
void walk(Avi& avi, size_t at, size_t end, int depth, bool& video) {
    const uint8_t* data = avi.data.data();
    while (at + 8 <= end) {
        const uint8_t* tag = data + at;
        const size_t size = u32(data + at + 4), body = at + 8;
        if (size > end - body) return;
        if (is(tag, "LIST")) {
            if (size >= 4 && depth < 4) walk(avi, body + 4, body + size, depth + 1, video);
        } else if (is(tag, "strh") && size >= 32) {
            video = is(data + body, "vids");
            if (video) {
                avi.scale = static_cast<int>(u32(data + body + 20));
                avi.rate = static_cast<int>(u32(data + body + 24));
            }
        } else if (is(tag, "strf") && video && size >= 20) {
            avi.width = static_cast<int>(u32(data + body + 4));
            avi.height = static_cast<int>(u32(data + body + 8));
            if (!is(data + body + 16, "IV50")) throw std::runtime_error("avi: the video is not Indeo 5");
        } else if (is(tag, "strf") && size >= 16) {
            if (u16(data + body) != 1) throw std::runtime_error("avi: the sound is not PCM");
            avi.channels = u16(data + body + 2);
            avi.sample_rate = static_cast<int>(u32(data + body + 4));
            avi.bits = u16(data + body + 14);
        } else if (tag[2] == 'd' && (tag[3] == 'c' || tag[3] == 'b')) {
            avi.frames.push_back({body, size});
        } else if (tag[2] == 'w' && tag[3] == 'b') {
            avi.sound.insert(avi.sound.end(), data + body, data + body + size);
        }
        at = body + size + (size & 1);
    }
}

}  // namespace

Avi read_avi(std::vector<uint8_t> data) {
    Avi avi;
    avi.data = std::move(data);
    if (avi.data.size() < 12 || !is(avi.data.data(), "RIFF") || !is(avi.data.data() + 8, "AVI "))
        throw std::runtime_error("avi: not an AVI file");
    bool video = false;
    walk(avi, 12, avi.data.size(), 0, video);
    if (avi.width <= 0 || avi.height <= 0 || avi.rate <= 0 || avi.scale <= 0 || avi.frames.empty())
        throw std::runtime_error("avi: no video");
    if (avi.rate > kMaxTiming || avi.scale > kMaxTiming) throw std::runtime_error("avi: bad frame rate");
    const bool plain = (avi.channels == 1 || avi.channels == 2) && (avi.bits == 8 || avi.bits == 16) &&
                       avi.sample_rate > 0 && avi.sample_rate <= kMaxSampleRate;
    if (!avi.sound.empty() && !plain) throw std::runtime_error("avi: odd sound format");
    return avi;
}

}  // namespace rr
