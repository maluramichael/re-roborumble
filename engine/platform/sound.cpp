#include "platform/sound.h"

#include <windows.h>

#include <mmsystem.h>

#include <algorithm>
#include <array>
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
    return out;
}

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

}  // namespace rr
