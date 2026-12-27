// The music of the CD as Ogg Vorbis files, MUSIC/Track02.ogg to Track09.ogg as GOG ships them.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rr {

// A track that is decoded while it plays.
class MusicStream {
public:
    // `name` is for the error. Throws std::runtime_error if it is no Ogg Vorbis file.
    MusicStream(std::vector<uint8_t> file, const std::string& name);
    ~MusicStream();
    MusicStream(const MusicStream&) = delete;
    MusicStream& operator=(const MusicStream&) = delete;

    int rate() const;
    // The next stereo pairs; fewer than asked for at the end.
    size_t read(int16_t* out, size_t pairs);
    void rewind();

private:
    struct Decoder;
    std::unique_ptr<Decoder> decoder_;
};

// The file of a track beside the archives in `pak_folder`, in any upper and lower case; empty without one.
std::wstring find_music(const std::wstring& pak_folder, int track);
// Throws std::runtime_error if it cannot be read or is no music.
std::unique_ptr<MusicStream> open_music(const std::wstring& path);

}  // namespace rr
