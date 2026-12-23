#include "gfx/png.h"

#include <algorithm>
#include <fstream>

#include "platform/files.h"

namespace rr {
namespace {

void put_u32(std::vector<uint8_t>& out, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(v >> shift));
}

uint32_t crc32(const uint8_t* data, size_t size) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void chunk(std::vector<uint8_t>& out, const char* kind, const std::vector<uint8_t>& body) {
    put_u32(out, static_cast<uint32_t>(body.size()));
    const size_t from = out.size();
    out.insert(out.end(), kind, kind + 4);
    out.insert(out.end(), body.begin(), body.end());
    put_u32(out, crc32(out.data() + from, out.size() - from));
}

}  // namespace

std::vector<uint8_t> encode_png(const Image& image) {
    std::vector<uint8_t> raw;
    for (int y = 0; y < image.height; ++y) {
        raw.push_back(0);  // filter: none
        for (int x = 0; x < image.width; ++x) {
            const uint32_t p = image.pixels[static_cast<size_t>(y) * image.width + x];
            raw.insert(raw.end(),
                       {static_cast<uint8_t>(p >> 16), static_cast<uint8_t>(p >> 8), static_cast<uint8_t>(p)});
        }
    }
    std::vector<uint8_t> packed = {0x78, 0x01};  // zlib header
    for (size_t pos = 0; pos < raw.size();) {
        const size_t size = std::min<size_t>(raw.size() - pos, 65535);
        const uint16_t len = static_cast<uint16_t>(size), inverse = static_cast<uint16_t>(~len);
        packed.insert(packed.end(), {static_cast<uint8_t>(pos + size == raw.size()), static_cast<uint8_t>(len),
                                     static_cast<uint8_t>(len >> 8), static_cast<uint8_t>(inverse),
                                     static_cast<uint8_t>(inverse >> 8)});
        const auto from = raw.begin() + static_cast<std::ptrdiff_t>(pos);
        packed.insert(packed.end(), from, from + static_cast<std::ptrdiff_t>(size));
        pos += size;
    }
    uint32_t a = 1, b = 0;  // Adler-32
    for (const uint8_t byte : raw) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    put_u32(packed, b << 16 | a);

    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'}, header;
    put_u32(header, image.width);
    put_u32(header, image.height);
    header.insert(header.end(), {8, 2, 0, 0, 0});  // 8 bit RGB
    chunk(out, "IHDR", header);
    chunk(out, "IDAT", packed);
    chunk(out, "IEND", {});
    return out;
}

bool write_png(const std::wstring& path, const Image& image) {
    const std::vector<uint8_t> data = encode_png(image);
    std::ofstream file(stream_name(path), std::ios::binary);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    return !file.fail();
}

}  // namespace rr
