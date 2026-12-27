#include "platform/music.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <utility>

#include "platform/files.h"
#include "stb_vorbis_api.h"

namespace rr {
namespace {

constexpr int kMaxRate = 192000;
constexpr size_t kMaxFile = 256u << 20;  // the tracks of the CD have 2 to 5 MB
// All the decoder may take: it believes the lengths in the file, a broken one asked for 2 GB.
constexpr size_t kDecoderMemory = 4u << 20;

struct Close {
    void operator()(FILE* file) const { std::fclose(file); }
};

}  // namespace

struct MusicStream::Decoder {
    std::vector<uint8_t> file;  // read while it plays
    std::vector<char> memory = std::vector<char>(kDecoderMemory);
    stb_vorbis* vorbis = nullptr;
    int rate = 0;

    Decoder() = default;
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;
    ~Decoder() {
        if (vorbis) stb_vorbis_close(vorbis);
    }
};

MusicStream::MusicStream(std::vector<uint8_t> file, const std::string& name) : decoder_(std::make_unique<Decoder>()) {
    decoder_->file = std::move(file);
    if (decoder_->file.empty() || decoder_->file.size() > kMaxFile) throw std::runtime_error(name + ": no music file");
    const stb_vorbis_alloc memory{decoder_->memory.data(), static_cast<int>(decoder_->memory.size())};
    int error = 0;
    decoder_->vorbis =
        stb_vorbis_open_memory(decoder_->file.data(), static_cast<int>(decoder_->file.size()), &error, &memory);
    if (!decoder_->vorbis)
        throw std::runtime_error(name + ": not an Ogg Vorbis file (error " + std::to_string(error) + ")");
    const unsigned rate = stb_vorbis_get_info(decoder_->vorbis).sample_rate;
    if (rate == 0 || rate > kMaxRate) throw std::runtime_error(name + ": bad sample rate");
    decoder_->rate = static_cast<int>(rate);
}

MusicStream::~MusicStream() = default;

int MusicStream::rate() const {
    return decoder_->rate;
}

size_t MusicStream::read(int16_t* out, size_t pairs) {
    size_t done = 0;
    while (done < pairs) {
        const size_t wanted = std::min<size_t>(pairs - done, 4096);
        const int got =
            stb_vorbis_get_samples_short_interleaved(decoder_->vorbis, 2, out + done * 2, static_cast<int>(wanted * 2));
        if (got <= 0) break;
        done += static_cast<size_t>(got);
    }
    return done;
}

void MusicStream::rewind() {
    stb_vorbis_seek_start(decoder_->vorbis);
}

std::wstring find_music(const std::wstring& pak_folder, int track) {
    const std::wstring number = std::to_wstring(track);
    const std::wstring name = L"MUSIC/Track" + std::wstring(number.size() < 2 ? L"0" : L"") + number + L".ogg";
    // PAK lies in DATA of the game or in the game itself, MUSIC beside it or beside DATA.
    for (const wchar_t* up : {L"/../", L"/../../"}) {
        std::wstring path = pak_folder + up + name;
        if (file_exists(path)) return path;
    }
    return {};
}

std::unique_ptr<MusicStream> open_music(const std::wstring& path) {
    const std::string name = narrow(path);
    const std::unique_ptr<FILE, Close> file(open_for_reading(path));
    if (!file) throw std::runtime_error(name + ": cannot be read");
    std::vector<uint8_t> data;
    std::vector<uint8_t> part(1 << 16);
    while (const size_t got = std::fread(part.data(), 1, part.size(), file.get())) {
        data.insert(data.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(got));
        if (data.size() > kMaxFile) break;
    }
    return std::make_unique<MusicStream>(std::move(data), name);
}

}  // namespace rr
