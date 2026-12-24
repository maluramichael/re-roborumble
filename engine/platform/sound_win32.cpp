#include <windows.h>

#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "platform/sound.h"
#include "platform/window.h"

namespace rr {

namespace {

struct Voice {
    HWAVEOUT out = nullptr;
    WAVEHDR head{};
    WAVEFORMATEX format{};

    // False if there is nothing to play it on. waveOut only reads the samples, they have to stay.
    bool open(const Sample& sample, bool repeat = false) {
        close();
        format = {};
        std::memcpy(&format, sample.format, std::min<size_t>(sample.format_size, sizeof(format)));
        format.cbSize = 0;
        if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
            out = nullptr;
            return false;
        }
        head = {};
        head.lpData = reinterpret_cast<LPSTR>(const_cast<uint8_t*>(sample.data));
        head.dwBufferLength = static_cast<DWORD>(sample.size);
        if (waveOutPrepareHeader(out, &head, sizeof(head)) != MMSYSERR_NOERROR) close();
        if (out && repeat) head.dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP, head.dwLoops = 0xFFFFFFFF;
        if (out && waveOutWrite(out, &head, sizeof(head)) != MMSYSERR_NOERROR) close();
        return out != nullptr;
    }

    // What the device has played of it.
    double seconds() const {
        MMTIME time{};
        time.wType = TIME_SAMPLES;
        if (!out || waveOutGetPosition(out, &time, sizeof(time)) != MMSYSERR_NOERROR) return 0;
        if (time.wType == TIME_SAMPLES) return static_cast<double>(time.u.sample) / format.nSamplesPerSec;
        if (time.wType == TIME_BYTES) return static_cast<double>(time.u.cb) / format.nAvgBytesPerSec;
        return 0;
    }

    void close() {
        if (!out) return;
        waveOutReset(out);
        waveOutUnprepareHeader(out, &head, sizeof(head));
        waveOutClose(out);
        out = nullptr;
    }
};

}  // namespace

// ponytail: a device per sound, Windows mixes them; one mixer of its own once volume and position are wanted.
struct Voices::Impl {
    std::array<Voice, 8> voices;
    size_t next = 0;
    Voice loop;
    const std::vector<uint8_t>* looping = nullptr;
};

Voices::Voices() : impl_(std::make_unique<Impl>()) {}

Voices::~Voices() {
    for (Voice& v : impl_->voices) v.close();
    impl_->loop.close();
}

void Voices::ambient(const std::vector<uint8_t>* wav) {
    if (wav == impl_->looping) return;
    impl_->looping = wav;
    impl_->loop.close();
    if (!wav) return;
    const Sample sample = parse_wav(*wav);
    if (sample.data) impl_->loop.open(sample, true);
}

bool Voices::play(const std::vector<uint8_t>& wav) {
    const Sample sample = parse_wav(wav);
    return sample.data && impl_->voices[impl_->next++ % impl_->voices.size()].open(sample);
}

void play_film_sound(std::vector<uint8_t> wav, const std::string& name) {
    struct Film {
        std::vector<uint8_t> data;  // the voice reads it while it plays
        Sample sample;
        std::string name;
        int peak = 0;
        Voice voice;
        ~Film() { voice.close(); }
    };
    static Film film;
    if (film.sample.data) log_film_sound(film.name, film.sample, film.voice.seconds(), film.peak);
    film.voice.close();
    film.data = std::move(wav);
    film.name = name;
    film.sample = parse_wav(film.data);
    if (!film.sample.data) return;
    film.peak = peak_of(film.sample);
    // Zeros instead of the film (16 bit): the device runs through them as it would through the sound.
    if (background_mode())
        std::fill_n(film.data.begin() + (film.sample.data - film.data.data()), film.sample.size, uint8_t{0});
    film.voice.open(film.sample);
}

}  // namespace rr
