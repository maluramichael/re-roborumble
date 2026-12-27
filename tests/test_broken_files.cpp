// Broken game files must end in a std::runtime_error, never in a crash, a read out of bounds or a giant allocation. The
// cases change files at random places, always the same ones (seeded). They find most with the sanitizers
// (platforms.yml, docs/building.md). ROBORUMBLE_TEST_BROKEN_ROUNDS multiplies how often each file is changed.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/avi.h"
#include "assets/font.h"
#include "assets/indeo5.h"
#include "assets/map.h"
#include "assets/mesh.h"
#include "assets/pak.h"
#include "assets/picture.h"
#include "assets/text.h"
#include "assets/texture.h"
#include "game/dialog.h"
#include "game/films.h"
#include "game/menu.h"
#include "game/mission.h"
#include "game/preview.h"
#include "game/report.h"
#include "game/save.h"
#include "game/world.h"
#include "platform/files.h"
#include "platform/mixer.h"
#include "platform/music.h"
#include "re/test.h"
#include "support.h"
#include "tone_ogg.h"

using re::test::check;
using rr::test::temp_folder;
using rr::test::write_file;

namespace {

using Bytes = std::vector<uint8_t>;
using Read = std::function<void(const Bytes&)>;

Bytes bytes(const std::string& text) {
    return {text.begin(), text.end()};
}

std::string text_of(const Bytes& data) {
    return {data.begin(), data.end()};
}

int rounds(int normal) {
    const char* times = std::getenv("ROBORUMBLE_TEST_BROKEN_ROUNDS");
    return times ? normal * std::atoi(times) : normal;
}

// A xorshift, the same numbers on every system.
class Dice {
public:
    explicit Dice(uint32_t seed) : state_(seed) {}
    uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }
    size_t below(size_t limit) { return limit ? (next() >> 4) % limit : 0; }

private:
    uint32_t state_;
};

// Only success or a std::runtime_error with a message counts. Anything else, std::bad_alloc and std::out_of_range too,
// means that a value of the file was believed.
void must_read_or_refuse(const std::string& what, const std::function<void()>& read) {
    try {
        read();
    } catch (const std::runtime_error& error) {
        if (error.what()[0] == 0) check(false, what + ": refused without a message");
    } catch (const std::exception& error) {
        check(false, what + ": " + error.what());
    }
}

bool refuses(const std::function<void()>& read) {
    try {
        read();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

// Overwrites 1, 2 or 4 bytes with a value that is likely to hurt: limits, small numbers, neighbours of the old one.
void change_value(Bytes& data, size_t at, Dice& dice) {
    static constexpr uint32_t kNasty[] = {0,      1,       2,          0x7f,       0xff,       0x7fff,     0xffff,
                                          0x8000, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff, 0x7fc00000, 0x7f000000};
    static constexpr size_t kWidths[] = {1, 2, 4};
    const size_t width = std::min(kWidths[dice.below(std::size(kWidths))], data.size() - at);
    uint32_t value = 0;
    std::memcpy(&value, data.data() + at, width);
    switch (dice.below(3)) {
        case 0:
            value = kNasty[dice.below(std::size(kNasty))];
            break;
        case 1:
            value = dice.next();
            break;
        default:
            value += static_cast<uint32_t>(dice.below(9)) - 4u;
            break;
    }
    std::memcpy(data.data() + at, &value, width);
}

Bytes changed_binary(Bytes data, Dice& dice) {
    // Mostly at the front, where the counts and offsets are.
    for (size_t n = dice.below(4) + 1; n > 0; --n)
        change_value(data, dice.below(dice.below(2) ? data.size() : std::min<size_t>(data.size(), 0x80)), dice);
    if (dice.below(8) == 0) data.resize(dice.below(data.size()));
    return data;
}

// Another number for one of the file, a line lost or twice, or a stray character.
Bytes changed_text(const Bytes& data, Dice& dice) {
    static constexpr const char* kNumbers[] = {
        "0",           "-1",   "1",   "17",  "255", "100000", "2147483647",
        "-2147483648", "1e30", "nan", "inf", "x",   "",       "99999999999999999999"};
    static constexpr const char* kStray[] = {"\v", "\r", " ", "=", ",", ":", "[", "]", "\\", "@", "\xff", ">>", "\n"};
    std::string text = text_of(data);
    for (size_t n = dice.below(3) + 1; n > 0 && !text.empty(); --n) {
        const size_t at = dice.below(text.size());
        const size_t start = text.rfind('\n', at), line = start == std::string::npos ? 0 : start + 1;
        const size_t end = std::min(text.find('\n', at), text.size() - 1) + 1;
        const size_t digit = text.find_first_of("-0123456789", at);
        switch (dice.below(6)) {
            case 0:
                if (line < end) text.erase(line, end - line);
                break;
            case 1:
                if (line < end) text.insert(line, text.substr(line, end - line));
                break;
            case 2:
                text.insert(at, kStray[dice.below(std::size(kStray))]);
                break;
            default:
                if (digit == std::string::npos) break;
                text.replace(digit, std::min(text.find_first_not_of("-.0123456789", digit), text.size()) - digit,
                             kNumbers[dice.below(std::size(kNumbers))]);
        }
    }
    if (dice.below(16) == 0) text.resize(dice.below(text.size()));
    return bytes(text);
}

bool is_text(const Bytes& data) {
    return std::none_of(data.begin(), data.end(), [](uint8_t c) { return c == 0; });
}

void read_changed(const std::string& name, const Bytes& good, int count, const Read& read) {
    Dice dice(0x7654321u + static_cast<uint32_t>(good.size()));
    const bool text = is_text(good);
    for (int round = 0; round < count && !good.empty(); ++round) {
        const Bytes data = text && dice.below(4) ? changed_text(good, dice) : changed_binary(good, dice);
        must_read_or_refuse(name + " round " + std::to_string(round), [&] { read(data); });
    }
}

struct Format {
    std::string extension;
    Read read;
};

void draw_with(const rr::Font& font) {
    rr::Image page{64, 32, std::vector<uint32_t>(64 * 32), {}};
    std::string all;
    for (int c = 1; c < 256; ++c) all += static_cast<char>(c);
    font.draw(page, 5, 20, all);
    int top = 0, advance = 0;
    for (const char c : all) font.glyph(c, top, advance);
}

void mix(const Bytes& wav) {
    rr::Mixer mixer(44100);
    const auto file = std::make_shared<const Bytes>(wav);
    mixer.play(file);
    mixer.play(file, -500, 2000, true);
    mixer.film(wav);
    std::vector<int16_t> out(2 * 2000);
    for (int i = 0; i < 3; ++i) mixer.render(out.data(), out.size() / 2);
    rr::peak_of(rr::parse_wav(wav));
}

// Half a second of the music, twice from its start.
void listen(const Bytes& ogg) {
    rr::MusicStream music(ogg, "broken.ogg");
    std::vector<int16_t> out(2 * 4000);
    for (int i = 0; i < 2; ++i) {
        music.read(out.data(), out.size() / 2);
        music.rewind();
    }
}

void run_all(const Bytes& data) {
    const rr::DialogFile file = rr::parse_dialog(text_of(data));
    const rr::Dialog dialog(file, {});
    for (const auto& node : file.nodes) {
        rr::Variables variables;
        dialog.run(node.first, variables);
    }
}

// The readers that need nothing but the bytes of their file.
const std::vector<Format>& formats() {
    static const std::vector<Format> all = {
        {"3df", [](const Bytes& b) { rr::decode_3df(b); }},
        {"tga", [](const Bytes& b) { rr::decode_tga(b); }},
        {"pcx", [](const Bytes& b) { rr::decode_pcx(b); }},
        {"msh",
         [](const Bytes& b) {
             rr::Model model = rr::parse_mesh(b, {});
             rr::snap_to_texels(model, [](const rr::Material&) { return std::array<int, 2>{64, 64}; });
             rr::footprint(model, 1, 1);
         }},
        {"msa", [](const Bytes& b) { rr::parse_animation(b); }},
        {"txt", [](const Bytes& b) { rr::parse_mesh(bytes("Mesh: a"), b); }},
        {"lgd", [](const Bytes& b) { rr::parse_lgd(b); }},
        {"wav", mix},
        {"ogg", listen},
        {"dlg", run_all},
        {"scr", [](const Bytes& b) { rr::parse_intro(text_of(b)); }},
        {"seq", [](const Bytes& b) { rr::parse_seq(text_of(b)); }},
        {"dsc", [](const Bytes& b) { rr::parse_subtitles(text_of(b)); }},
        {"dat", [](const Bytes& b) { rr::parse_records(b, 0, 1); }},
    };
    return all;
}

void put(Bytes& out, uint32_t value, int count = 4) {
    for (int i = 0; i < count; ++i) out.push_back(static_cast<uint8_t>(value >> 8 * i));
}

void put(Bytes& out, const std::string& text) {
    out.insert(out.end(), text.begin(), text.end());
}

Bytes wav_of(uint32_t rate, const Bytes& samples) {
    Bytes out;
    put(out, "RIFF");
    put(out, static_cast<uint32_t>(36 + samples.size()));
    put(out, "WAVEfmt ");
    put(out, 16);
    put(out, 1, 2);  // PCM
    put(out, 1, 2);  // mono
    put(out, rate);
    put(out, rate);
    put(out, 1, 2);
    put(out, 8, 2);
    put(out, "data");
    put(out, static_cast<uint32_t>(samples.size()));
    out.insert(out.end(), samples.begin(), samples.end());
    return out;
}

// One triangle and its material.
Bytes small_mesh() {
    Bytes body;
    put(body, std::string("\1a"));
    put(body, 3);
    for (const float v : {0.f, 0.f, 0.f, 0.f, 0.f, 9.f, 0.f, 0.f, 1.f, 0.f, 0.f, 9.f, 1.f, 0.f, 1.f}) {
        uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        put(body, bits);
    }
    put(body, 1);
    for (const uint32_t index : {0, 1, 2, 0}) put(body, index, 2);
    put(body, 1);
    put(body, 0);
    Bytes out = bytes("BMSH");
    put(out, 1, 2);
    put(out, std::string("\1m\1t"));
    put(out, 1);
    put(out, static_cast<uint32_t>(out.size() + 4 + body.size()));
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

Bytes small_animation() {
    Bytes out = bytes("BMSA");
    put(out, 2);
    put(out, 1);
    put(out, std::string("\1a"));
    for (int frame = 0; frame < 2; ++frame) {
        put(out, 0, 2);
        for (int i = 0; i < 12; ++i) put(out, 0x3f800000);
    }
    return out;
}

Bytes small_tga() {
    Bytes out(18);
    out[2] = 2;
    out[12] = out[14] = 4;
    out[16] = 24;
    out.resize(18 + 4 * 4 * 3, 7);
    return out;
}

Bytes small_pcx() {
    Bytes out(128);
    out[0] = 10, out[2] = 1, out[3] = 8, out[8] = 3, out[10] = 3, out[65] = 1, out[66] = 4;
    for (int row = 0; row < 4; ++row) put(out, 0x01C4, 2);
    out.push_back(12);
    out.resize(out.size() + 768, 9);
    return out;
}

Bytes small_texture() {
    Bytes out = bytes("3df v1.1\nyiq\nlod range: 1 4\naspect ratio: 1 1\n");
    out.resize(out.size() + 80 + 16 + 4 + 1, 5);
    return out;
}

class BitWriter {
public:
    BitWriter& bits(uint32_t value, int count) {
        for (int i = 0; i < count; ++i, ++used_) {
            if (used_ % 8 == 0) out_.push_back(0);
            out_.back() |= static_cast<uint8_t>((value >> i & 1) << used_ % 8);
        }
        return *this;
    }
    BitWriter& align() {
        used_ = out_.size() * 8;
        return *this;
    }
    const Bytes& data() const { return out_; }

private:
    Bytes out_;
    size_t used_ = 0;
};

// A key frame without a coded block; size is the number the format has for 80x60 (10) or 640x480 (0). planes: how many
// of the three follow.
Bytes empty_film_frame(uint32_t size, int planes) {
    BitWriter out;
    out.bits(0x1F, 5).bits(0, 3).bits(0, 8);          // start code, key frame, number
    out.bits(0, 8).bits(0, 3).bits(size, 4);          // group of pictures: flags, bands, size
    out.bits(0, 6);                                   // luma: four 8x8 blocks
    out.bits(0, 1).bits(1, 1).bits(1, 1).bits(0, 3);  // colour: one 4x4 block
    out.align().bits(0, 23).bits(0, 1).align();
    out.bits(0, 8).bits(0, 3).align();  // frame flags
    for (int plane = 0; plane < planes; ++plane)
        out.bits(0, 8).bits(0, 1).bits(0, 5).align().bits(1, 1).align();  // a band with an empty tile
    return out.data();
}

void chunk(Bytes& out, const std::string& tag, const Bytes& body) {
    put(out, tag);
    put(out, static_cast<uint32_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
    if (body.size() & 1) out.push_back(0);
}

Bytes film_of(const std::vector<Bytes>& frames) {
    Bytes video(32), picture(20), sound(16);
    std::memcpy(video.data(), "vids", 4);
    video[20] = 1, video[24] = 15;
    picture[4] = 80, picture[8] = 60;
    std::memcpy(&picture[16], "IV50", 4);
    sound[0] = 1, sound[2] = 1, sound[4] = 100, sound[14] = 8;
    Bytes list = bytes("AVI ");
    chunk(list, "strh", video);
    chunk(list, "strf", picture);
    chunk(list, "strh", Bytes(32));
    chunk(list, "strf", sound);
    for (const Bytes& frame : frames) {
        chunk(list, "00dc", frame);
        chunk(list, "01wb", Bytes(7, 128));
    }
    Bytes out;
    chunk(out, "RIFF", list);
    return out;
}

// What the game does with a film: every picture and the sound.
void show_film(const Bytes& data) {
    const rr::Avi film = rr::read_avi(data);
    rr::Yuv410 picture;
    for (size_t i = 0; i < std::min<size_t>(film.frames.size(), 8); ++i) {
        const rr::Avi::Chunk& frame = film.frames[i];
        if (frame.size == 0) continue;
        must_read_or_refuse("frame " + std::to_string(i),
                            [&] { rr::decode_indeo5(film.data.data() + frame.offset, frame.size, picture); });
        const size_t luma = static_cast<size_t>(picture.width) * picture.height;
        const size_t chroma = static_cast<size_t>(picture.chroma_width()) * picture.chroma_height();
        check(picture.y.size() == luma && picture.u.size() == chroma && picture.v.size() == chroma,
              "the planes have the size of the picture, also after a broken frame");
    }
}

// An archive with these files.
Bytes archive_of(const std::vector<std::pair<std::string, Bytes>>& files) {
    Bytes out = bytes("VFSD");
    put(out, static_cast<uint32_t>(files.size()));
    for (const auto& [name, data] : files) {
        out.push_back(static_cast<uint8_t>(name.size()));
        put(out, name);
        put(out, static_cast<uint32_t>(data.size()));
        out.insert(out.end(), data.begin(), data.end());
    }
    put(out, "DSFV");
    return out;
}

// The archives of the game with one file in place of the original: a later archive wins.
class Overlay {
public:
    Overlay(const rr::PakSet& game, const std::string& name, const std::set<std::string>& folders)
        : folder_(temp_folder(std::wstring(name.begin(), name.end()).c_str())) {
        std::vector<std::pair<std::string, Bytes>> files;
        for (const std::string& file : game.names())
            if (file.find('/') == std::string::npos || folders.count(file.substr(0, file.find('/'))))
                files.emplace_back(file, game.read(file));
        write_file(folder_ + L"/a.pak", archive_of(files));
    }
    ~Overlay() {
        rr::test::remove_file(folder_ + L"/a.pak");
        rr::test::remove_file(folder_ + L"/z.pak");
    }
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;

    rr::PakSet with(const std::string& name, const Bytes& data) const {
        write_file(folder_ + L"/z.pak", archive_of({{name, data}}));
        return rr::PakSet(folder_);
    }

private:
    std::wstring folder_;
};

rr::PakSet paks_of(const std::string& game_dir) {
    return rr::PakSet(rr::find_pak_folder(rr::test::widen(game_dir)));
}

const std::vector<std::string> kMapFiles = {"bf", "dct", "flp", "map", "lts", "ini", "trg", "ir", "lgd"};

// A map of 4 x 4 cells in its files, one of them replaced.
std::vector<std::pair<std::string, Bytes>> small_map(const std::string& extension = {}, const Bytes& other = {}) {
    Bytes ground;
    put(ground, 4);
    put(ground, 4);
    for (int cell = 0; cell < 16; ++cell) put(ground, std::string("\0\0\xff\xff\0\0\0\0\0", 9));
    std::vector<std::pair<std::string, Bytes>> files = {
        {"bf", ground},
        {"dct", bytes("floor\r\n")},
        {"flp", Bytes(2048)},
        {"map", bytes("crate,1,1,0,0\r\n")},
        {"lts", bytes("LightNo=1\r\nx=1 y=1 z=-1 r=1 g=1 b=1 intensity=1 range=100 shadow=0\r\n")},
        {"ini", bytes("[map]\r\nlightX=1\r\nshadow_level=3\r\n")},
        {"trg", bytes("pos:(1,1) obst_pos:(1,1) type: 1 name: crate\r\n")},
        {"ir", bytes("1\r\n1 1 0 0 0 -1\r\n")},
    };
    for (auto& [name, data] : files) {
        if (name == extension) data = other;
        name.insert(0, "maps/m/m.");
    }
    files.emplace_back("obstcls.dat", bytes("crate,crate,1,1\r\n"));
    files.emplace_back("obstcls.ini", bytes("[crate]\r\nlightMult=1\r\n"));
    return files;
}

// A folder for each case: they run next to each other.
rr::PakSet small_paks(const std::vector<std::pair<std::string, Bytes>>& files, const wchar_t* name = L"broken-map") {
    const std::wstring folder = temp_folder(name);
    write_file(folder + L"/bkg.pak", archive_of(files));
    return rr::PakSet(folder);
}

}  // namespace

// Every reader on zeros, ones and noise of many lengths, behind the first bytes it asks for.
RE_TEST(broken_files_of_every_kind) {
    const std::vector<std::string> heads = {"",
                                            "BMSH",
                                            std::string("BMSA\1\0\0\0\1\0\0\0", 12),
                                            "RIFF    WAVE",
                                            std::string("OggS\0\2", 6),
                                            "3df v1.1\nyiq\n",
                                            ":a\n>>b\n    "};
    Dice dice(0x2468ace1u);
    for (const Format& format : formats())
        for (const std::string& head : heads)
            for (const size_t size : {0u, 1u, 4u, 16u, 0x7cu, 0x400u, 0x1800u})
                for (int kind = 0; kind < 3; ++kind) {
                    Bytes data = bytes(head);
                    for (size_t i = 0; i < size; ++i)
                        data.push_back(kind == 0 ? 0 : kind == 1 ? 0xff : static_cast<uint8_t>(dice.next() >> 8));
                    must_read_or_refuse(format.extension + ", kind " + std::to_string(kind) + ", " +
                                            std::to_string(data.size()) + " bytes",
                                        [&] { format.read(data); });
                }
}

// Small files that are right, changed often.
RE_TEST(broken_made_up_files) {
    const std::vector<std::pair<std::string, Bytes>> files = {
        {"msh", small_mesh()},
        {"msh", bytes("Mesh: a\nX: 0 Y: 0 Z: 0 U: 0 V: 0\nX: 9 Y: 0 Z: 0 U: 1 V: 0\nX: 0 Y: 9 Z: 0 U: 0 V: 1\n"
                      "A: 0 B: 1 C: 2 Smoothing: 1 Material: m\nMatrix:\n1 0 0\n0 1 0\n0 0 1\nTranslation:\n0 0 0\n")},
        {"msa", small_animation()},
        {"tga", small_tga()},
        {"pcx", small_pcx()},
        {"3df", small_texture()},
        {"wav", wav_of(22050, Bytes(300, 200))},
        {"ogg", rr::test::tone_ogg()},
        {"dlg", bytes(":a\r\nTALKER\r\n  >>b\r\n    text@more #x\r\nIF v = 1 THEN b ELSE a\r\n:b\r\nGOTO a\r\n")},
        {"scr", bytes("president_text one \\\r\ntwo\r\nside_a_text three\r\n")},
        {"seq", bytes("2\r\n0 -35 4100 4100 -1500 90\r\n90 0 4100 4100 -1500 90\r\n")},
        {"dsc", bytes("1.5 ->one@two\r\n3 ->\r\n")},
        {"dat", bytes("side a 1: 195 100 3\r\n")},
        {"lgd", Bytes(560)},
        {"txt", bytes("m,txt\\cat\\Cat\r\nn,EFFECT\\JET\r\n")},
    };
    for (const auto& [extension, good] : files)
        for (const Format& format : formats())
            if (format.extension == extension) {
                format.read(good);
                read_changed("made up ." + extension, good, rounds(3000), format.read);
            }
    const Bytes fnt(256 * 24);
    read_changed("made up .fnt", fnt, rounds(500), [](const Bytes& b) { draw_with(rr::Font(small_pcx(), b)); });
}

RE_TEST(broken_made_up_films) {
    const Bytes good = film_of({empty_film_frame(10, 3), {}, empty_film_frame(10, 3)});
    show_film(good);
    read_changed("made up film", good, rounds(4000), show_film);
    // A film whose second frame claims another size and then ends.
    rr::Yuv410 picture;
    const Bytes first = empty_film_frame(10, 3), second = empty_film_frame(0, 1);
    rr::decode_indeo5(first.data(), first.size(), picture);
    check(picture.width == 80 && picture.height == 60, "the first frame is 80x60");
    check(refuses([&] { rr::decode_indeo5(second.data(), second.size(), picture); }), "a cut off frame is refused");
    check(picture.width == 80 && picture.y.size() == 80 * 60, "and leaves the picture as it was");
}

RE_TEST(broken_sound_rates) {
    for (const uint32_t rate : {0u, 1u, 22050u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) mix(wav_of(rate, Bytes(3, 9)));
}

RE_TEST(broken_dialog_line_without_a_word) {
    const rr::DialogFile file = rr::parse_dialog(":a\r\n\v\r\nQUESTION x\r\n");
    check(file.nodes.at("a").commands.size() == 1, "a line of other white space is no command");
}

RE_TEST(broken_made_up_maps) {
    rr::load_map(small_paks(small_map()), "m");
    const auto refused = [](const std::string& extension, const Bytes& data) {
        return refuses([&] { rr::load_map(small_paks(small_map(extension, data)), "m"); });
    };
    Bytes narrow;
    put(narrow, 1);
    put(narrow, 1);
    narrow.resize(17);
    check(refused("bf", narrow), "a map without an inside is refused");
    Bytes deep = small_map()[0].second;
    deep[8 + 6] = 5;
    check(refused("bf", deep), "a corner below the fourth step is refused");
    check(refused("map", bytes("crate,2147483647,1,0,0\r\n")), "an obstacle far off the map is refused");
    check(refused("ir", bytes("1\r\n4 1 0 0 0 -1\r\n")), "a robot off the map is refused");
    for (const std::string& extension : kMapFiles) {
        const auto files = small_map();
        const auto good = std::find_if(files.begin(), files.end(),
                                       [&](const auto& file) { return file.first == "maps/m/m." + extension; });
        if (good == files.end()) continue;
        read_changed("made up ." + extension, good->second, rounds(100), [&](const Bytes& b) {
            const rr::PakSet paks = small_paks(small_map(extension, b));
            const rr::Map map = rr::load_map(paks, "m");
            check(map.field.cells.size() == static_cast<size_t>(map.field.width) * map.field.height, "all cells");
        });
    }
}

RE_TEST(broken_numbers) {
    check(rr::whole_number("600 ; ticks", "a") == 600 && rr::whole_number("", "a") == 0, "whole numbers");
    check(rr::real_number("-2.5", "a") == -2.5f && rr::whole_part(-2.5f, "a") == -2, "real numbers");
    for (const char* text : {"2147483647", "-99999999999999999999"})
        check(refuses([&] { rr::whole_number(text, "a"); }), std::string(text) + " is refused");
    for (const char* text : {"nan", "inf", "-1e30"})
        check(refuses([&] { rr::real_number(text, "a"); }), std::string(text) + " is refused");
    check(refuses([] { rr::whole_part(4e9f, "a"); }), "a real number too large for a whole one is refused");
    for (const char* line : {"shadow_level = nan", "fogColor = 1e30"})
        check(refuses([&] { rr::load_map(small_paks(small_map("ini", bytes(line)), L"broken-numbers"), "m"); }), line);
}

RE_TEST(broken_models) {
    const Bytes good = small_mesh();
    rr::parse_mesh(good, {});
    // This is the first place that holds a 9.0, an x.
    const Bytes nine{0, 0, 0x10, 0x41};
    const auto at = std::search(good.begin(), good.end(), nine.begin(), nine.end()) - good.begin();
    for (const uint32_t bits : {0x7fc00000u, 0x7f800000u, 0x7f000000u}) {
        Bytes bad = good;
        std::memcpy(bad.data() + at, &bits, sizeof(bits));
        check(refuses([&] { rr::parse_mesh(bad, {}); }), "a vertex nowhere is refused");
    }
}

RE_TEST(broken_saves) {
    const std::wstring folder = temp_folder(L"broken-saves");
    const std::string good = "re-roborumble save 1\nname=a\nside=0\nmoney=2500000\nCURRENT_LEVEL=2\nend\n";
    read_changed("save", bytes(good), rounds(500), [&](const Bytes& b) {
        write_file(folder + L"/rr-save1.txt", b);
        rr::read_save(folder, 1);
    });
    rr::test::remove_file(folder + L"/rr-save1.txt");
}

// Every file of the game that a reader takes alone.
RE_TEST_DATA(broken_files_of_the_game) {
    const rr::PakSet paks = paks_of(game_dir);
    int changed = 0;
    for (const std::string& name : paks.names()) {
        const std::string extension = name.substr(name.find_last_of('.') + 1);
        for (const Format& format : formats())
            if (format.extension == extension) {
                read_changed(name, paks.read(name), rounds(4), format.read);
                ++changed;
            }
        if (extension != "fnt") continue;
        const Bytes pcx = paks.read(name.substr(0, name.size() - 3) + "pcx");
        read_changed(name, paks.read(name), rounds(20), [&](const Bytes& b) { draw_with(rr::Font(pcx, b)); });
    }
    check(changed > 1000, std::to_string(changed) + " files changed");
}

RE_TEST_DATA(broken_films_of_the_game) {
    for (const wchar_t* name : {L"/PAK2/TOPWARE.AVI", L"/PAK2/RR-LOGO.AVI"}) {
        const std::wstring path = rr::test::widen(game_dir) + name;
        if (!rr::file_exists(path)) continue;  // GOG's version comes without films
        const rr::Avi film = rr::read_avi(rr::test::read_file(path));
        std::vector<Bytes> frames;
        for (size_t i = 0; i < std::min<size_t>(film.frames.size(), 40); ++i) {
            const auto from = film.data.begin() + static_cast<std::ptrdiff_t>(film.frames[i].offset);
            frames.emplace_back(from, from + static_cast<std::ptrdiff_t>(film.frames[i].size));
        }
        for (const Bytes& frame : frames) read_changed("film frame", film_of({frame}), rounds(5), show_film);
    }
}

namespace {

const std::vector<std::string> kRules = {"adjust.ini", "reflux.ini", "obstcls.dat", "obstcls.ini"};

// The files of a mission and the rules, as the mission reads them, then some of the game with what was accepted.
void play_broken(const std::string& game_dir, int level) {
    const std::string map = (level < 10 ? "a-0" : "a-") + std::to_string(level);
    const rr::PakSet game = paks_of(game_dir);
    const Overlay overlay(game, "broken-mission-" + map, {"maps", "elements", "effect", "robots"});
    const auto play = [&](const std::string& name, int count) {
        read_changed(name, game.read(name), count, [&](const Bytes& b) {
            rr::World world(overlay.with(name, b), 0, level, {});
            for (int i = 0; i < 60; ++i) world.tick();
        });
    };
    for (const std::string& extension : kMapFiles) play("maps/" + map + "/" + map + "." + extension, rounds(4));
    for (const std::string& name : kRules) play(name, rounds(12));
}

// Reads the scene of a map with one file changed and lets it move.
class BrokenScene {
public:
    BrokenScene(const std::string& game_dir, const std::string& map, const std::string& folder)
        : game_(paks_of(game_dir)),
          map_(map),
          overlay_(game_, folder, {"maps", "elements", "elemtxt", "bkg", "txt", "effect", "robots", "credits"}) {}
    const rr::PakSet& game() const { return game_; }
    void draw(const std::string& name, int count) const {
        read_changed(name, game_.read(name), count, [&](const Bytes& b) {
            const rr::PakSet paks = overlay_.with(name, b);
            const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
            rr::Scene scene = rr::load_scene(paks, map_, *renderer);
            for (int frame = 0; frame < 3; ++frame) rr::animate(scene, frame, frame);
        });
    }

private:
    rr::PakSet game_;
    std::string map_;
    Overlay overlay_;
};

// The same files as the picture of a mission needs them.
void draw_broken(const std::string& game_dir, const std::string& map) {
    const BrokenScene scene(game_dir, map, "broken-scene-" + map);
    for (const std::string& extension : kMapFiles) scene.draw("maps/" + map + "/" + map + "." + extension, rounds(2));
    for (const std::string& name : kRules) scene.draw(name, rounds(6));
}

}  // namespace

RE_TEST_DATA(broken_mission_01) {
    play_broken(game_dir, 1);
}
RE_TEST_DATA(broken_mission_03) {
    play_broken(game_dir, 3);
}
RE_TEST_DATA(broken_mission_05) {
    play_broken(game_dir, 5);
}
RE_TEST_DATA(broken_mission_13) {
    play_broken(game_dir, 13);
}
RE_TEST_DATA(broken_mission_16) {
    play_broken(game_dir, 16);
}

// What a file on its own cannot show: numbers that fit neither the rules nor the map.
RE_TEST_DATA(broken_mission_values) {
    const rr::PakSet game = paks_of(game_dir);
    const Overlay overlay(game, "broken-values", {"maps", "elements", "effect", "robots"});
    const auto refused = [&](const std::string& name, const Bytes& data) {
        return refuses([&] { rr::World(overlay.with(name, data), 0, 1, {}); });
    };
    check(!refused("maps/a-01/a-01.ir", bytes("1\r\n4 4 1 2 2 -1\r\n")), "a robot of the computer");
    for (const char* robot : {"4 4 4 2 2 -1", "4 4 1 17 2 -1", "4 4 1 2 -1 -1", "4 4 1 2 2 9"})
        check(refused("maps/a-01/a-01.ir", bytes(std::string("1\r\n") + robot + "\r\n")),
              std::string("refused: robot ") + robot);
    Bytes bases = game.read("maps/a-01/a-01.lgd");
    const float outside = 90000;
    std::memcpy(bases.data() + 12, &outside, sizeof(outside));
    check(refused("maps/a-01/a-01.lgd", bases), "a base off the map is refused");
}

RE_TEST_DATA(broken_scene_01) {
    draw_broken(game_dir, "a-01");
}
RE_TEST_DATA(broken_scene_04) {
    draw_broken(game_dir, "a-04");
}
RE_TEST_DATA(broken_scene_16) {
    draw_broken(game_dir, "a-16");
}

// The models that stand on a map: sizes and places that only show once they are put on their cells.
RE_TEST_DATA(broken_obstacles) {
    const BrokenScene scene(game_dir, "a-04", "broken-obstacles");
    int models = 0;
    for (const std::string& name : scene.game().names()) {
        const std::string extension = name.substr(name.find_last_of('.') + 1);
        if (name.rfind("elements/", 0) != 0 || (extension != "msh" && extension != "msa" && extension != "m")) continue;
        scene.draw(name, rounds(1));
        ++models;
    }
    check(models > 50, std::to_string(models) + " models changed");
}

namespace {

// All the game but its sounds.
std::set<std::string> silent_folders(const rr::PakSet& game) {
    std::set<std::string> folders;
    for (const std::string& name : game.names())
        if (name.find('/') != std::string::npos && name.rfind("wav/", 0) != 0)
            folders.insert(name.substr(0, name.find('/')));
    return folders;
}

}  // namespace

RE_TEST_DATA(broken_menu) {
    const rr::PakSet game = paks_of(game_dir);
    const Overlay overlay(game, "broken-menu", silent_folders(game));
    for (const char* name : {"common.dlg", "a-robo.dlg", "a-advsr.dlg", "intro.scr", "lang.ini", "lev-a1.seq"}) {
        if (!game.contains(name)) continue;
        read_changed(name, game.read(name), rounds(6), [&](const Bytes& b) {
            const rr::PakSet paks = overlay.with(name, b);
            rr::Menu menu(paks, {}, 1);
            menu.picture();
            for (const int key : {0x28, 0x0D, 0x0D, 0x26, 0x0D}) {
                menu.key(key);
                menu.tick(50);
                menu.picture();
            }
        });
    }
}

// The whole mission on screen.
RE_TEST_DATA(broken_mission_on_screen) {
    const rr::PakSet game = paks_of(game_dir);
    const Overlay overlay(game, "broken-screen", silent_folders(game));
    for (const char* name : {"adjust.ini", "reflux.ini", "effect/bigjebut.bmd", "effect/base/baza_g.msh",
                             "effect/base/baza_g.msa", "effect/romb/romb.msa", "robots/chaingun.msa"}) {
        if (!game.contains(name)) continue;
        read_changed(name, game.read(name), rounds(12), [&](const Bytes& b) {
            const rr::PakSet paks = overlay.with(name, b);
            const std::unique_ptr<rr::Renderer> renderer = rr::make_soft_renderer(nullptr);
            rr::Mission mission(paks, 0, 1, *renderer);
            for (int frame = 0; frame < 20; ++frame) mission.frame({});
        });
    }
}
