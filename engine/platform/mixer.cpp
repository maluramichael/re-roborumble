#include "platform/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace rr {
namespace {

constexpr size_t kMusicPart = 2048;  // pairs decoded at once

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

double gain_of(int volume) {
    return volume <= kSilent ? 0 : std::pow(10.0, std::min(volume, 0) / 2000.0);
}

}  // namespace

Mixer::Id Mixer::play(std::shared_ptr<const std::vector<uint8_t>> wav, int volume, int pan, bool repeats) {
    Track track;
    track.sample = parse_wav(*wav);
    if (!format_of(track.sample).channels) return 0;
    track.file = std::move(wav);
    track.repeats = repeats;
    Id id = 0;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (voices_.size() >= kVoices) {
            const auto oldest = std::find_if(voices_.begin(), voices_.end(), [](const Track& t) { return !t.repeats; });
            voices_.erase(oldest == voices_.end() ? voices_.begin() : oldest);
        }
        if (++last_ == 0) ++last_;
        id = track.id = last_;
        voices_.push_back(std::move(track));
    }
    change(id, volume, pan);
    return id;
}

void Mixer::change(Id id, int volume, int pan) {
    const double left = gain_of(volume - std::max(pan, 0)), right = gain_of(volume + std::min(pan, 0));
    const std::lock_guard<std::mutex> lock(mutex_);
    for (Track& t : voices_)
        if (t.id == id) t.left = left, t.right = right;
}

void Mixer::stop(Id id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [id](const Track& t) { return t.id == id; }),
                  voices_.end());
}

bool Mixer::playing(Id id) const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::any_of(voices_.begin(), voices_.end(), [id](const Track& t) { return t.id == id; });
}

void Mixer::film(std::vector<uint8_t> wav) {
    Track track;
    track.file = std::make_shared<const std::vector<uint8_t>>(std::move(wav));
    track.sample = parse_wav(*track.file);
    if (!format_of(track.sample).channels) track.sample = {};
    const std::lock_guard<std::mutex> lock(mutex_);
    film_ = std::move(track);
    film_seconds_ = 0;
}

double Mixer::film_seconds() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return film_seconds_;
}

void Mixer::music(std::unique_ptr<MusicStream> stream, bool repeats) {
    Music next;
    next.stream = std::move(stream);
    next.repeats = repeats;
    const std::lock_guard<std::mutex> lock(mutex_);
    std::swap(music_, next);
}

void Mixer::music_gain(double gain) {
    const std::lock_guard<std::mutex> lock(mutex_);
    music_gain_ = std::clamp(gain, 0.0, 1.0);
}

bool Mixer::music_playing() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return music_.stream != nullptr;
}

void Mixer::add(Track& t) {
    const Format f = format_of(t.sample);
    if (!f.channels) return;  // nothing playing
    const size_t frames = t.sample.size / (f.channels * (f.bits / 8));
    const double step = static_cast<double>(f.rate) / rate_;
    for (size_t pair = 0; pair < sum_.size() / 2; ++pair, t.at += step) {
        if (t.at >= static_cast<double>(frames)) {
            if (!t.repeats || !frames) {
                t.sample = {};
                return;
            }
            t.at = std::fmod(t.at, static_cast<double>(frames));  // a step can be longer than the sound
        }
        const size_t first = static_cast<size_t>(t.at);
        const size_t second = first + 1 < frames ? first + 1 : t.repeats ? 0 : first;
        const double part = t.at - static_cast<double>(first);
        for (int channel = 0; channel < 2; ++channel) {
            const int a = value(t.sample, f, first, channel), b = value(t.sample, f, second, channel);
            sum_[pair * 2 + channel] += static_cast<int32_t>((a + part * (b - a)) * (channel ? t.right : t.left));
        }
    }
}

// Decodes on, behind the last pair that is still needed. False at the end of music that does not repeat.
bool Mixer::more_music() {
    const size_t done = std::min(static_cast<size_t>(music_.at), music_.pairs.size() / 2);
    music_.pairs.erase(music_.pairs.begin(), music_.pairs.begin() + static_cast<std::ptrdiff_t>(done * 2));
    music_.at -= static_cast<double>(done);
    const size_t kept = music_.pairs.size() / 2;
    music_.pairs.resize((kept + kMusicPart) * 2);
    size_t got = music_.stream->read(music_.pairs.data() + kept * 2, kMusicPart);
    if (got == 0 && music_.repeats) {
        music_.stream->rewind();
        got = music_.stream->read(music_.pairs.data() + kept * 2, kMusicPart);
    }
    music_.pairs.resize((kept + got) * 2);
    return got > 0;
}

void Mixer::add_music() {
    if (!music_.stream) return;
    const double step = static_cast<double>(music_.stream->rate()) / rate_;
    for (size_t pair = 0; pair < sum_.size() / 2; ++pair, music_.at += step) {
        while (static_cast<size_t>(music_.at) + 1 >= music_.pairs.size() / 2)
            if (!more_music()) {
                music_ = {};
                return;
            }
        const size_t first = static_cast<size_t>(music_.at);
        const double part = music_.at - static_cast<double>(first);
        for (size_t channel = 0; channel < 2; ++channel) {
            const int a = music_.pairs[first * 2 + channel], b = music_.pairs[first * 2 + 2 + channel];
            sum_[pair * 2 + channel] += static_cast<int32_t>((a + part * (b - a)) * music_gain_);
        }
    }
}

void Mixer::render(int16_t* out, size_t pairs) {
    const std::lock_guard<std::mutex> lock(mutex_);
    sum_.assign(pairs * 2, 0);
    for (Track& t : voices_) add(t);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Track& t) { return !t.sample.data; }),
                  voices_.end());
    if (const Format f = format_of(film_.sample); f.channels) {
        const size_t frames = film_.sample.size / (f.channels * (f.bits / 8));
        const double length = static_cast<double>(frames) / f.rate;
        add(film_);
        const bool ended = !film_.sample.data;
        film_seconds_ = ended ? length : film_.at / f.rate;
    }
    add_music();
    int32_t peak = 32767;
    for (const int32_t s : sum_) peak = std::max(peak, static_cast<int32_t>(std::abs(s) * level_));
    // Called some fifty times a second: from half volume back to full takes under a second.
    gain_ = std::min(gain_ * 1.02, 32767.0 / peak);
    for (size_t i = 0; i < sum_.size(); ++i) out[i] = static_cast<int16_t>(sum_[i] * gain_ * level_);
}

}  // namespace rr
