// The films against ffmpeg: the checksums in video_ref.h are ffmpeg's, made by tools/video_ref.py.
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/avi.h"
#include "assets/indeo5.h"
#include "assets/pak.h"
#include "re/test.h"
#include "support.h"
#include "video_ref.h"

using re::test::check;

namespace {

// As ffmpeg's framecrc counts it: Adler-32 that starts at 0.
uint32_t adler(const std::vector<uint8_t>& data, uint32_t sum) {
    uint32_t a = sum & 0xFFFF, b = sum >> 16;
    for (const uint8_t byte : data) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

uint32_t crc(const uint8_t* data, size_t size) {
    uint32_t value = 0xFFFFFFFF;
    for (size_t i = 0; i < size; ++i) {
        value ^= data[i];
        for (int bit = 0; bit < 8; ++bit) value = value >> 1 ^ (0xEDB88320 & (0 - (value & 1)));
    }
    return ~value;
}

}  // namespace

// A broken frame must be refused, not read past its end.
RE_TEST(video_rejects_broken_data) {
    for (const std::vector<uint8_t>& data : {std::vector<uint8_t>{}, {0x00}, {0x1F, 0x00}, {0x3F, 0x00, 0x00}}) {
        rr::Yuv410 picture;
        bool rejected = false;
        try {
            rr::decode_indeo5(data.data(), data.size(), picture);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        check(rejected, "a cut off or foreign frame is rejected");
    }
    bool rejected = false;
    try {
        rr::read_avi({'R', 'I', 'F', 'F', 0, 0, 0, 0, 'A', 'V', 'I', ' '});
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    check(rejected, "an AVI without video is rejected");
}

RE_TEST_DATA(video_films_as_ffmpeg_decodes_them) {
    const std::string paks = rr::find_pak_folder(rr::test::path_of_argument(game_dir));
    long long matched = 0, total = 0;
    for (const VideoRef& film : kVideos) {
        const std::string name = film.name;
        const std::vector<uint8_t> file =
            rr::test::read_file(paks + "/../PAK2/" + rr::test::path_of_argument(name) + ".avi");
        total += film.frame_count;
        if (file.empty()) {
            check(false, name + ": the film is in PAK2");
            continue;
        }
        const rr::Avi avi = rr::read_avi(file);
        check(static_cast<int>(avi.frames.size()) == film.frame_count, name + ": number of pictures");
        rr::Yuv410 picture;
        int bad = 0, first_bad = -1;
        const int count = std::min(static_cast<int>(avi.frames.size()), film.frame_count);
        for (int i = 0; i < count; ++i) {
            try {
                rr::decode_indeo5(avi.data.data() + avi.frames[i].offset, avi.frames[i].size, picture);
            } catch (const std::runtime_error& error) {
                check(false, name + " picture " + std::to_string(i) + ": " + error.what());
                break;
            }
            if (adler(picture.v, adler(picture.u, adler(picture.y, 0))) == film.frames[i])
                ++matched;
            else if (bad++ == 0)
                first_bad = i;
        }
        check(bad == 0,
              name + ": " + std::to_string(bad) + " pictures differ, the first is " + std::to_string(first_bad));

        check(avi.sample_rate == 22050 && avi.channels == 2 && avi.bits == 16, name + ": 16 bit stereo, 22050 Hz");
        check(avi.sound.size() == film.sound_bytes,
              name + ": length of the sound, " + std::to_string(avi.sound.size()));
        check(crc(avi.sound.data(), avi.sound.size()) == film.sound_crc, name + ": the sound");
    }
    check(matched == total, "all pictures as ffmpeg's, " + std::to_string(matched) + " of " + std::to_string(total));
    re::test::progress("video_frames", matched, total);
}
