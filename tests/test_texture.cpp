#include <stdexcept>
#include <string>
#include <vector>

#include "assets/pak.h"
#include "assets/texture.h"
#include "re/test.h"
#include "support.h"

using re::test::check;

namespace {

std::vector<uint8_t> file(const std::string& format, const std::string& sizes, const std::vector<uint8_t>& body) {
    const std::string head = "3df v1.1\n" + format + "\n" + sizes + "\n";
    std::vector<uint8_t> data(head.begin(), head.end());
    data.insert(data.end(), body.begin(), body.end());
    return data;
}

bool rejects(const std::vector<uint8_t>& data) {
    try {
        rr::decode_3df(data);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}  // namespace

RE_TEST(texture_decodes_formats) {
    const std::string two_by_one = "lod range: 2 2\naspect ratio: 2 1";
    const rr::Image gray = rr::decode_3df(file("i8", two_by_one, {0, 200}));
    check(gray.width == 2 && gray.height == 1 && gray.pixels == std::vector<uint32_t>{0xFF000000, 0xFFC8C8C8}, "i8");
    const rr::Image wide = rr::decode_3df(file("rgb565", two_by_one, {0xF8, 0x00, 0x00, 0x1F}));
    check(wide.pixels == std::vector<uint32_t>{0xFFFF0000, 0xFF0000FF}, "rgb565, big endian");
    std::vector<uint8_t> yiq(80 + 2, 0);
    yiq[3] = 100;              // luma 1 = 100
    yiq[32 + 6 + 1] = 50;      // I 1, red +50
    yiq[56 + 2 * 6 + 5] = 30;  // Q 2, blue +30
    yiq[80] = 1 << 4 | 1 << 2 | 2;
    yiq[81] = 1 << 4;
    check(rr::decode_3df(file("yiq", two_by_one, yiq)).pixels == std::vector<uint32_t>{0xFF966482, 0xFF646464}, "yiq");
    check(rr::decode_3df(file("yiq", two_by_one, yiq)).palette.size() == 256, "yiq: the colours of the table");
    check(rr::decode_3df(file("i8", "lod range: 1 2\naspect ratio: 1 1", {1, 2, 3, 4, 5})).pixels.size() == 4,
          "only the largest mip level");
    check(rejects(file("i8", two_by_one, {0})), "a short file is rejected");
    check(rejects(file("argb1555", two_by_one, {0, 0})), "an unknown format is rejected");
    check(rejects(file("i8", "lod range: 2 2\naspect ratio: 3000000 4000000", {0, 0})), "an absurd aspect is rejected");
}

RE_TEST_DATA(texture_decodes_all) {
    const rr::PakSet paks(rr::find_pak_folder(rr::test::path_of_argument(game_dir)));
    int decoded = 0, total = 0;
    for (const std::string& name : paks.names()) {
        if (name.size() < 4 || name.compare(name.size() - 4, 4, ".3df") != 0) continue;
        ++total;
        try {
            rr::decode_3df(paks.read(name));
            ++decoded;
        } catch (const std::runtime_error& error) {
            check(false, name + ": " + error.what());
        }
    }
    check(total == 702 && decoded == total, std::to_string(decoded) + " of " + std::to_string(total) + " textures");
    re::test::progress("textures", decoded, total);
}
