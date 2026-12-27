// Sound on SDL2 (macOS): the voices are added up in the callback of re::sdl::AudioOutput (anvil), which stays silent in
// background mode.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <utility>

#include "platform/sound.h"
#include "re/sdl/audio_output.h"

namespace rr {
namespace {

constexpr uint32_t kRate = 44100;

// One sound on its way: samples of 8 bits without a sign or 16 with one, mono or stereo.
struct Track {
    Track() = default;

    const uint8_t* data = nullptr;
    size_t frames = 0, channels = 1, bytes = 1;
    double at = 0, step = 1;  // in frames
    bool repeats = false;

    explicit Track(const Sample& sample) {
        uint16_t count = 0, bits = 0;
        uint32_t rate = 0;
        std::memcpy(&count, sample.format + 2, 2);
        std::memcpy(&rate, sample.format + 4, 4);
        std::memcpy(&bits, sample.format + 14, 2);
        if (count < 1 || count > 2 || rate == 0 || (bits != 8 && bits != 16)) return;
        channels = count;
        bytes = bits / 8;
        frames = sample.size / (channels * bytes);
        step = static_cast<double>(rate) / kRate;
        data = sample.data;
    }

    double value(size_t frame, size_t channel) const {
        const uint8_t* p = data + (frame * channels + channel) * bytes;
        if (bytes == 1) return (*p - 128) * 256;
        int16_t v = 0;
        std::memcpy(&v, p, 2);
        return v;
    }

    // Adds itself to the stereo sums; false once it has ended.
    bool add(std::vector<int>& sums) {
        for (size_t i = 0; i + 1 < sums.size(); i += 2, at += step) {
            // A step can be longer than the sound.
            if (repeats && frames && at >= static_cast<double>(frames)) at = std::fmod(at, static_cast<double>(frames));
            const size_t now = static_cast<size_t>(at);
            if (now >= frames) return false;
            const size_t next = std::min(now + 1, frames - 1);
            for (size_t side = 0; side < 2; ++side) {
                const size_t channel = std::min(side, channels - 1);
                const double a = value(now, channel), b = value(next, channel);
                sums[i + side] += static_cast<int>(a + (b - a) * (at - static_cast<double>(now)));
            }
        }
        return true;
    }
};

class Mixer {
public:
    // With all voices taken the oldest gives way.
    void play(const Track& track, size_t voices) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (tracks_.size() >= voices) tracks_.erase(tracks_.begin());
        tracks_.push_back(track);
    }

    // The one track that repeats beside the voices; none if it has no data.
    void repeat(const Track& track) {
        const std::lock_guard<std::mutex> lock(mutex_);
        loop_ = track;
    }

    // Returns how far the track that sounded last got, in its own frames.
    double stop() {
        const std::lock_guard<std::mutex> lock(mutex_);
        tracks_.clear();
        return std::exchange(taken_, 0);
    }

private:
    void render(int16_t* out, size_t frames) {
        const std::lock_guard<std::mutex> lock(mutex_);
        sums_.assign(frames * 2, 0);
        const auto ended = [this](Track& t) {
            const bool goes_on = t.add(sums_);
            taken_ = std::min(t.at, static_cast<double>(t.frames));
            return !goes_on;
        };
        tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(), ended), tracks_.end());
        if (loop_.data) loop_.add(sums_);
        std::transform(sums_.begin(), sums_.end(), out,
                       [](int v) { return static_cast<int16_t>(std::clamp(v, -32768, 32767)); });
    }

    std::mutex mutex_;
    std::vector<Track> tracks_;
    std::vector<int> sums_;
    Track loop_;
    double taken_ = 0;
    // Last: it starts at once and ends first.
    re::sdl::AudioOutput output_{kRate, [this](int16_t* out, size_t frames) { render(out, frames); },
                                 "ROBORUMBLE_BACKGROUND"};
};

}  // namespace

struct Voices::Impl {
    Mixer mixer;
    const std::vector<uint8_t>* looping = nullptr;
};

Voices::Voices() : impl_(std::make_unique<Impl>()) {}

Voices::~Voices() = default;

void Voices::ambient(const std::vector<uint8_t>* wav) {
    if (wav == impl_->looping) return;
    impl_->looping = wav;
    Track track;
    if (wav) {
        const Sample sample = parse_wav(*wav);
        if (sample.data) track = Track(sample);
    }
    track.repeats = true;
    impl_->mixer.repeat(track);
}

bool Voices::play(const std::vector<uint8_t>& wav) {
    const Sample sample = parse_wav(wav);
    if (!sample.data) return false;
    const Track track(sample);
    if (track.data) impl_->mixer.play(track, 8);
    return track.data != nullptr;
}

// The output of anvil is silent in background mode and takes the samples all the same.
void play_film_sound(std::vector<uint8_t> wav, const std::string& name) {
    static std::vector<uint8_t> playing;  // the mixer reads the memory while it plays
    static Sample sample;
    static std::string sounding;
    static int peak = 0;
    static Mixer mixer;
    const double frames = mixer.stop();
    if (sample.data) {
        uint32_t rate = 0;
        std::memcpy(&rate, sample.format + 4, 4);
        log_film_sound(sounding, sample, rate ? frames / rate : 0, peak);
    }
    playing = std::move(wav);
    sounding = name;
    sample = parse_wav(playing);
    if (!sample.data) return;
    peak = peak_of(sample);
    const Track track(sample);
    if (track.data) mixer.play(track, 1);
}

}  // namespace rr
