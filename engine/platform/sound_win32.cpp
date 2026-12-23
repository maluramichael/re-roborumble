#include <windows.h>

#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "platform/sound.h"

namespace rr {

// ponytail: a device per sound, Windows mixes them; one mixer of its own once volume and position are wanted.
struct Voices::Impl {
    struct Voice {
        HWAVEOUT out = nullptr;
        WAVEHDR head{};
    };
    std::array<Voice, 8> voices;
    size_t next = 0;

    static void close(Voice& v) {
        if (!v.out) return;
        waveOutReset(v.out);
        waveOutUnprepareHeader(v.out, &v.head, sizeof(v.head));
        waveOutClose(v.out);
        v.out = nullptr;
    }
};

Voices::Voices() : impl_(std::make_unique<Impl>()) {}

Voices::~Voices() {
    for (Impl::Voice& v : impl_->voices) Impl::close(v);
}

bool Voices::play(const std::vector<uint8_t>& wav) {
    const Sample sample = parse_wav(wav);
    if (!sample.data) return false;
    Impl::Voice& v = impl_->voices[impl_->next++ % impl_->voices.size()];
    Impl::close(v);
    WAVEFORMATEX format{};
    std::memcpy(&format, sample.format, std::min<size_t>(sample.format_size, sizeof(format)));
    format.cbSize = 0;
    if (waveOutOpen(&v.out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        v.out = nullptr;
        return false;
    }
    // waveOut only reads the samples.
    v.head = {};
    v.head.lpData = reinterpret_cast<LPSTR>(const_cast<uint8_t*>(sample.data));
    v.head.dwBufferLength = static_cast<DWORD>(sample.size);
    if (waveOutPrepareHeader(v.out, &v.head, sizeof(v.head)) != MMSYSERR_NOERROR ||
        waveOutWrite(v.out, &v.head, sizeof(v.head)) != MMSYSERR_NOERROR)
        Impl::close(v);
    return v.out != nullptr;
}

void play_film_sound(std::vector<uint8_t> wav) {
    static std::vector<uint8_t> playing;  // PlaySound reads the memory while it plays
    PlaySoundA(nullptr, nullptr, 0);
    playing = std::move(wav);
    if (!playing.empty())
        PlaySoundA(reinterpret_cast<LPCSTR>(playing.data()), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
}

}  // namespace rr
