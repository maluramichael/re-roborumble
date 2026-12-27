#include "platform/sound.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace rr {

Sample parse_wav(const std::vector<uint8_t>& file) {
    Sample out;
    if (file.size() < 12 || std::memcmp(file.data(), "RIFF", 4) != 0 || std::memcmp(file.data() + 8, "WAVE", 4) != 0)
        return out;
    // Chunks of a four letter name, a 32 bit length and, after an odd length, a byte of padding.
    for (size_t at = 12; at + 8 <= file.size();) {
        uint32_t length = 0;
        std::memcpy(&length, file.data() + at + 4, 4);
        const size_t body = at + 8;
        if (length > file.size() - body) break;
        if (std::memcmp(file.data() + at, "fmt ", 4) == 0) out.format = file.data() + body, out.format_size = length;
        if (std::memcmp(file.data() + at, "data", 4) == 0) out.data = file.data() + body, out.size = length;
        at = body + length + (length & 1);
    }
    // 16 bytes of a PCMWAVEFORMAT, of which the first two say PCM.
    if (!out.data || out.format_size < 16 || out.format[0] != 1 || out.format[1] != 0) return {};
    uint32_t rate = 0;
    std::memcpy(&rate, out.format + 4, 4);
    if (rate == 0 || rate > kMaxSampleRate) return {};
    return out;
}

int peak_of(const Sample& sample) {
    int peak = 0;
    for (size_t at = 0; at + 1 < sample.size; at += 2) {
        int16_t value = 0;
        std::memcpy(&value, sample.data + at, 2);
        peak = std::max(peak, std::abs(static_cast<int>(value)));
    }
    return peak;
}

}  // namespace rr
