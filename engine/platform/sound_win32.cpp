// Sound on Windows: waveOut, which is there from Windows XP on. A thread keeps a few short buffers filled.
#include <windows.h>

#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <exception>
#include <thread>
#include <utility>

#include "platform/sound.h"
#include "platform/window.h"
#include "re/log.h"

namespace rr {
namespace {

constexpr size_t kPairs = 1024;  // of a buffer, 23 ms at 44100 Hz
constexpr size_t kBuffers = 4;
constexpr DWORD kWait = 10;  // ms, without a device

struct Buffer {
    WAVEHDR head{};
    std::array<int16_t, kPairs * 2> pairs{};
};

}  // namespace

struct SoundOutput::Impl {
    Impl(int rate, Render to_render) : rate_(rate), render_(std::move(to_render)) {
        if (!background_mode()) open();
        re::log_line("Audio: %s", out_ ? "waveOut" : "off, runs silently");
        thread_ = std::thread([this] { out_ ? feed() : run_silently(); });
    }
    ~Impl() {
        stop_ = true;
        if (done_) SetEvent(done_);
        thread_.join();
        close();
    }
    Impl(const Impl&) = delete;
    Impl& operator=(const Impl&) = delete;

private:
    void open() {
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 2;
        format.nSamplesPerSec = static_cast<DWORD>(rate_);
        format.wBitsPerSample = 16;
        format.nBlockAlign = 4;
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
        done_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!done_) return;
        if (waveOutOpen(&out_, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(done_), 0, CALLBACK_EVENT) !=
            MMSYSERR_NOERROR) {
            out_ = nullptr;
            return;
        }
        for (Buffer& buffer : buffers_) {
            buffer.head.lpData = reinterpret_cast<LPSTR>(buffer.pairs.data());
            buffer.head.dwBufferLength = static_cast<DWORD>(sizeof(buffer.pairs));
            if (waveOutPrepareHeader(out_, &buffer.head, sizeof(buffer.head)) != MMSYSERR_NOERROR) return close();
            buffer.head.dwFlags |= WHDR_DONE;  // to be filled
        }
    }

    void close() {
        if (out_) {
            waveOutReset(out_);
            for (Buffer& buffer : buffers_) waveOutUnprepareHeader(out_, &buffer.head, sizeof(buffer.head));
            waveOutClose(out_);
            out_ = nullptr;
        }
        if (done_) CloseHandle(done_);
        done_ = nullptr;
    }

    void render(int16_t* out, size_t pairs) {
        try {
            render_(out, pairs);
        } catch (const std::exception&) {
            std::fill_n(out, pairs * 2, int16_t{0});  // silence is better than the end of the game
        }
    }

    void feed() {
        while (!stop_) {
            for (Buffer& buffer : buffers_) {
                if (stop_ || !(buffer.head.dwFlags & WHDR_DONE)) continue;
                render(buffer.pairs.data(), kPairs);
                buffer.head.dwFlags &= ~static_cast<DWORD>(WHDR_DONE);
                // A device pulled out: the rest of the game runs on silently.
                if (waveOutWrite(out_, &buffer.head, sizeof(buffer.head)) != MMSYSERR_NOERROR) return run_silently();
            }
            WaitForSingleObject(done_, 100);
        }
    }

    void run_silently() {
        std::array<int16_t, kPairs * 2> scratch{};
        DWORD before = GetTickCount();
        DWORD rest = 0;  // thousandths of a pair
        while (!stop_) {
            const DWORD now = GetTickCount();
            // After a long stall at most a second is caught up.
            const DWORD due = std::min<DWORD>(now - before, 1000) * static_cast<DWORD>(rate_) + rest;
            before = now;
            rest = due % 1000;
            for (size_t left = due / 1000; left > 0 && !stop_;) {
                const size_t pairs = std::min(left, kPairs);
                render(scratch.data(), pairs);
                left -= pairs;
            }
            Sleep(kWait);
        }
    }

    const int rate_;
    const Render render_;
    HANDLE done_ = nullptr;
    HWAVEOUT out_ = nullptr;
    std::array<Buffer, kBuffers> buffers_{};
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

SoundOutput::SoundOutput(int rate, Render render) : impl_(std::make_unique<Impl>(rate, std::move(render))) {}

SoundOutput::~SoundOutput() = default;

}  // namespace rr
