#include "platform/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace rr {
namespace {

// The fields of the fmt chunk the mixer needs: channels, rate and bits.
struct Format {
    int channels = 0, rate = 0, bits = 0;
};

Format format_of(const Sample& sample) {
    if (!sample.data) return {};
    uint16_t channels = 0, bits = 0;
    uint32_t rate = 0;
    std::memcpy(&channels, sample.format + 2, 2);
    std::memcpy(&rate, sample.format + 4, 4);
    std::memcpy(&bits, sample.format + 14, 2);
    if ((channels != 1 && channels != 2) || (bits != 8 && bits != 16) || rate == 0) return {};
    return {channels, static_cast<int>(rate), bits};
}

int value(const Sample& sample, const Format& f, size_t frame, int channel) {
    const size_t at = (frame * f.channels + (f.channels == 2 ? channel : 0)) * (f.bits / 8);
    if (f.bits == 8) return (static_cast<int>(sample.data[at]) - 128) * 256;
    int16_t out = 0;
    std::memcpy(&out, sample.data + at, 2);
    return out;
}

}  // namespace

Mixer::Track Mixer::track(const std::vector<uint8_t>& wav, bool repeat) const {
    const Sample sample = parse_wav(wav);
    return {format_of(sample).channels ? sample : Sample{}, 0, repeat};
}

bool Mixer::play(const std::vector<uint8_t>& wav) {
    const Track t = track(wav, false);
    if (!t.sample.data) return false;
    voices_[next_++ % voices_.size()] = t;
    return true;
}

void Mixer::ambient(const std::vector<uint8_t>* wav) {
    if (wav == looping_) return;
    looping_ = wav;
    loop_ = wav ? track(*wav, true) : Track{};
}

void Mixer::film(std::vector<uint8_t> wav) {
    film_data_ = std::move(wav);
    film_ = track(film_data_, false);
}

void Mixer::add(Track& t, int rate, std::vector<int32_t>& sum) {
    const Format f = format_of(t.sample);
    if (!f.channels) return;  // nothing playing
    const size_t frames = t.sample.size / (f.channels * (f.bits / 8));
    const double step = static_cast<double>(f.rate) / rate;
    for (size_t pair = 0; pair < sum.size() / 2; ++pair, t.at += step) {
        if (t.at >= static_cast<double>(frames)) {
            if (!t.repeat || !frames) {
                t.sample = {};
                return;
            }
            t.at = std::fmod(t.at, static_cast<double>(frames));  // a step can be longer than the sound
        }
        const size_t first = static_cast<size_t>(t.at);
        const size_t second = first + 1 < frames ? first + 1 : t.repeat ? 0 : first;
        const double part = t.at - static_cast<double>(first);
        for (int channel = 0; channel < 2; ++channel) {
            const int a = value(t.sample, f, first, channel), b = value(t.sample, f, second, channel);
            sum[pair * 2 + channel] += a + static_cast<int32_t>(part * (b - a));
        }
    }
}

void Mixer::render(int16_t* out, size_t pairs) {
    sum_.assign(pairs * 2, 0);
    for (Track& t : voices_) add(t, rate_, sum_);
    add(loop_, rate_, sum_);
    add(film_, rate_, sum_);
    int32_t peak = 32767;
    for (const int32_t s : sum_) peak = std::max(peak, std::abs(s) / 2);
    // Called once a picture of the video: from half volume back to full takes under a second.
    gain_ = std::min(gain_ * 1.02, 32767.0 / peak);
    for (size_t i = 0; i < sum_.size(); ++i) out[i] = static_cast<int16_t>(sum_[i] * gain_ * 0.5);
}

}  // namespace rr
