#include "platform/music.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <utility>

#include "re/file.h"
#include "re/vorbis.h"

namespace rr {
namespace {

constexpr size_t kMaxFile = 256u << 20;  // the tracks of the CD have 2 to 5 MB

struct Close {
    void operator()(FILE* file) const { std::fclose(file); }
};

}  // namespace

struct MusicStream::Decoder {
    std::vector<uint8_t> file;  // read while it plays
    std::unique_ptr<re::VorbisDecoder> vorbis;
};

MusicStream::MusicStream(std::vector<uint8_t> file, const std::string& name) : decoder_(std::make_unique<Decoder>()) {
    decoder_->file = std::move(file);
    if (decoder_->file.empty() || decoder_->file.size() > kMaxFile) throw std::runtime_error(name + ": no music file");
    try {
        decoder_->vorbis =
            std::make_unique<re::VorbisDecoder>(re::ByteView{decoder_->file.data(), decoder_->file.size()});
    } catch (const std::runtime_error& error) {
        throw std::runtime_error(name + ": not an Ogg Vorbis file (" + error.what() + ")");
    }
}

MusicStream::~MusicStream() = default;

int MusicStream::rate() const {
    return static_cast<int>(decoder_->vorbis->rate());
}

size_t MusicStream::read(int16_t* out, size_t pairs) {
    const size_t done = decoder_->vorbis->read(out, pairs);
    // A mono file comes as one channel: double it, from the end so that it can be done in place.
    if (decoder_->vorbis->channels() == 1)
        for (size_t i = done; i-- > 0;) out[i * 2] = out[i * 2 + 1] = out[i];
    return done;
}

void MusicStream::rewind() {
    decoder_->vorbis->rewind();
}

std::string find_music(const std::string& pak_folder, int track) {
    const std::string number = std::to_string(track);
    const std::string name = "MUSIC/Track" + std::string(number.size() < 2 ? "0" : "") + number + ".ogg";
    // PAK lies in DATA of the game or in the game itself, MUSIC beside it or beside DATA.
    for (const char* up : {"/../", "/../../"}) {
        std::string path = pak_folder + up + name;
        if (re::file_exists(re::native_path(path))) return path;
    }
    return {};
}

std::unique_ptr<MusicStream> open_music(const std::string& path) {
    const std::string native = re::native_path(path);
    std::string data;
    // One byte more than allowed is enough for MusicStream to refuse the file.
    const size_t size = static_cast<size_t>(std::min<uint64_t>(re::file_size(native), kMaxFile + 1));
    if (!re::file_exists(native) || !re::read_range(native, 0, size, &data))
        throw std::runtime_error(path + ": cannot be read");
    return std::make_unique<MusicStream>(std::vector<uint8_t>(data.begin(), data.end()), path);
}

}  // namespace rr
