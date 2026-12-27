#include "assets/indeo5.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

#include "assets/indeo5_tables.h"

namespace rr {
namespace {

[[noreturn]] void fail(const char* what) {
    throw std::runtime_error(std::string("indeo5: ") + what);
}

// Bits from the lowest of each byte upwards.
class Bits {
public:
    Bits(const uint8_t* data, size_t size) : data_(data), size_(size) {}
    // count <= 24
    uint32_t get(int count) {
        if (pos_ + count > size_ * 8) fail("frame ends early");
        uint32_t window = 0;
        for (size_t i = 0; i < 4 && pos_ / 8 + i < size_; ++i)
            window |= static_cast<uint32_t>(data_[pos_ / 8 + i]) << 8 * i;
        const uint32_t value = window >> pos_ % 8 & ((1u << count) - 1);
        pos_ += count;
        return value;
    }
    void skip(int count) {
        for (; count > 24; count -= 24) get(24);
        get(count);
    }
    void align() { pos_ = (pos_ + 7) / 8 * 8; }
    size_t pos() const { return pos_; }

private:
    const uint8_t* data_;
    size_t size_, pos_ = 0;
};

// A code book is rows of codes: as many ones as the row's number, a zero except in the last row, then bits[row] bits,
// highest first. Symbols count through the rows.
struct Huffman {
    int rows;
    uint8_t bits[16];
};

constexpr Huffman kMacroblockBooks[8] = {
    {8, {0, 4, 5, 4, 4, 4, 6, 6}},
    {12, {0, 2, 2, 3, 3, 3, 3, 5, 3, 2, 2, 2}},
    {12, {0, 2, 3, 4, 3, 3, 3, 3, 4, 3, 2, 2}},
    {12, {0, 3, 4, 4, 3, 3, 3, 3, 3, 2, 2, 2}},
    {13, {0, 4, 4, 3, 3, 3, 3, 2, 3, 3, 2, 1, 1}},
    {9, {0, 4, 4, 4, 4, 3, 3, 3, 2}},
    {10, {0, 4, 4, 4, 4, 3, 3, 2, 2, 2}},
    {12, {0, 4, 4, 4, 3, 3, 2, 3, 2, 2, 2, 2}},
};
constexpr Huffman kBlockBooks[8] = {
    {10, {1, 2, 3, 4, 4, 7, 5, 5, 4, 1}},          {11, {2, 3, 4, 4, 4, 7, 5, 4, 3, 3, 2}},
    {12, {2, 4, 5, 5, 5, 5, 6, 4, 4, 3, 1, 1}},    {13, {3, 3, 4, 4, 5, 6, 6, 4, 4, 3, 2, 1, 1}},
    {11, {3, 4, 4, 5, 5, 5, 6, 5, 4, 2, 2}},       {13, {3, 4, 5, 5, 5, 5, 6, 4, 3, 3, 2, 1, 1}},
    {13, {3, 4, 5, 5, 5, 6, 5, 4, 3, 3, 2, 1, 1}}, {9, {3, 4, 4, 5, 5, 5, 6, 5, 5}},
};

int symbol(Bits& in, const Huffman& book) {
    int base = 0, row = 0;
    while (row < book.rows - 1 && in.get(1)) base += 1 << book.bits[row++];
    const int count = book.bits[row];
    if (count == 0 && book.rows == 1) in.get(1);
    const uint32_t read = count ? in.get(count) : 0;
    int low = 0;
    for (int i = 0; i < count; ++i) low |= static_cast<int>(read >> i & 1) << (count - 1 - i);
    const int value = base + low;
    if (value > 255) fail("bad code");
    return value;
}

// The book a header selects: none given, one of the eight, or its own rows.
Huffman read_book(Bits& in, bool given, const Huffman (&books)[8]) {
    if (!given) return books[7];
    const uint32_t selected = in.get(3);
    if (selected != 7) return books[selected];
    Huffman own = {static_cast<int>(in.get(4)), {}};
    if (own.rows == 0) fail("empty code book");
    for (int i = 0; i < own.rows; ++i) {
        own.bits[i] = static_cast<uint8_t>(in.get(4));
        // The longest code of a book is 13 bits.
        if (own.bits[i] + i + (i != own.rows - 1) > 13) fail("bad code book");
    }
    return own;
}

int to_signed(int value) {
    return -((value >> 1) ^ -(value & 1));
}

void butterfly(int& a, int& b) {
    const int difference = a - b;
    a += b;
    b = difference;
}

// The reflection with 1/2 and 5/4.
void reflect(int& a, int& b) {
    const int first = ((a + b * 2 + 2) >> 2) + a;
    b = ((a * 2 - b + 2) >> 2) - b;
    a = first;
}

// Inverse slant transforms of 8 and 4 values, stride apart, in place.
void slant8(int* v, int stride) {
    const int s1 = v[0], s4 = v[stride], s8 = v[2 * stride], s5 = v[3 * stride];
    const int s2 = v[4 * stride], s6 = v[5 * stride], s3 = v[6 * stride], s7 = v[7 * stride];
    int t1 = s1, t2 = s2, t3 = s3, t4 = s5 + ((s4 * 4 - s5 + 4) >> 3), t5 = s4 + ((-s4 - s5 * 4 + 4) >> 3);
    int t6 = s6, t7 = s7, t8 = s8;
    butterfly(t1, t5);
    butterfly(t2, t6);
    butterfly(t7, t3);
    butterfly(t4, t8);
    butterfly(t1, t2);
    reflect(t4, t3);
    butterfly(t5, t6);
    reflect(t8, t7);
    butterfly(t1, t4);
    butterfly(t2, t3);
    butterfly(t5, t8);
    butterfly(t6, t7);
    const int out[8] = {t1, t2, t3, t4, t5, t6, t7, t8};
    for (int i = 0; i < 8; ++i) v[i * stride] = out[i];
}

void slant4(int* v, int stride) {
    int t1 = v[0], t4 = v[stride], t2 = v[2 * stride], t3 = v[3 * stride];
    butterfly(t1, t2);
    reflect(t4, t3);
    butterfly(t1, t4);
    butterfly(t2, t3);
    v[0] = t1;
    v[stride] = t2;
    v[2 * stride] = t3;
    v[3 * stride] = t4;
}

// What differs between the luma plane (8x8 blocks, four to a macroblock) and the colour planes (one 4x4 block).
struct Kind {
    int block;  // edge length of a block
    int macroblock;
    const uint8_t* scan;
    const uint16_t* quant_base;
    const uint8_t* quant_scale;
    void (*transform)(int*, int);
};

constexpr uint8_t kZigzag8[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};
constexpr uint8_t kScan4[16] = {0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15};

constexpr Kind kLuma = {8, 16, kZigzag8, kQuantBase8, kQuantScale8, slant8};
constexpr Kind kChroma = {4, 4, kScan4, kQuantBase4, kQuantScale4, slant4};

struct Macroblock {
    int coded;    // one bit per block
    int q_delta;  // added to the quantizer of the band
};

struct Band {
    bool q_delta_present, q_delta_inherited;
    int quantizer;
    Huffman book;
    RunValueMap map;
};

Band read_band_header(Bits& in, int frame_flags) {
    const uint32_t flags = in.get(8);
    if (flags & 1) fail("empty band");
    if (frame_flags & 0x80) in.get(24);  // size of the band
    Band band = {};
    band.q_delta_present = (flags & 4) != 0;
    band.q_delta_inherited = (flags & 8) != 0 || !band.q_delta_present;
    int corrections = 0;
    uint8_t swaps[61][2];
    if (flags & 0x10) {
        corrections = static_cast<int>(in.get(8));
        if (corrections > 61) fail("too many corrections");
        for (int i = 0; i < corrections; ++i)
            for (uint8_t& index : swaps[i]) index = static_cast<uint8_t>(in.get(8));
    }
    band.map = kRunValueMaps[flags & 0x40 ? in.get(3) : 8];
    for (int i = 0; i < corrections; ++i) {
        const uint8_t a = swaps[i][0], b = swaps[i][1];
        std::swap(band.map.run[a], band.map.run[b]);
        std::swap(band.map.value[a], band.map.value[b]);
        if (a == band.map.eob || b == band.map.eob) band.map.eob ^= a ^ b;
        if (a == band.map.escape || b == band.map.escape) band.map.escape ^= a ^ b;
    }
    band.book = read_book(in, (flags & 0x80) != 0, kBlockBooks);
    if (in.get(1)) in.get(16);  // checksum
    band.quantizer = static_cast<int>(in.get(5));
    if (flags & 0x20) {  // header extension
        in.align();
        for (uint32_t length; (length = in.get(8)) != 0;) in.skip(static_cast<int>(length) * 8);
    }
    in.align();
    return band;
}

// The coefficients of one block, dequantized.
void read_block(Bits& in, const Band& band, const Kind& kind, int quant, int* out) {
    const int count = kind.block * kind.block;
    std::fill(out, out + count, 0);
    int at = -1;
    for (;;) {
        const int code = symbol(in, band.book);
        if (code == band.map.eob) break;
        int run, value;
        if (code == band.map.escape) {
            run = symbol(in, band.book) + 1;
            const int low = symbol(in, band.book);
            const int high = symbol(in, band.book);
            value = to_signed(high << 6 | low);
        } else {
            run = band.map.run[code];
            value = band.map.value[code];
        }
        at += run;
        if (at < 0 || at >= count) fail("block overflows");
        const int position = kind.scan[at];
        const int q = kind.quant_base[position] * quant >> 9;
        if (q > 1) value = value * q + (value > 0 ? 1 : value < 0 ? -1 : 0) * (((q ^ 1) - 1) >> 1);
        out[position] = value;
    }
    if (at < 0) fail("empty block");
}

// Macroblocks of the luma plane lend their quantizer deltas to those of the colour planes.
void decode_plane(Bits& in, int frame_flags, const Huffman& mb_book, bool luma, int width, int height,
                  std::vector<Macroblock>& luma_blocks, std::vector<uint8_t>& out) {
    const Kind& kind = luma ? kLuma : kChroma;
    const int size = kind.macroblock, block = kind.block;
    const int across = (width + size - 1) / size, down = (height + size - 1) / size;
    const int pitch = across * size;
    std::vector<int16_t> pixels(static_cast<size_t>(pitch) * down * size);

    const Band band = read_band_header(in, frame_flags);
    const size_t start = in.pos();
    if (!in.get(1)) {  // the tile is not empty
        uint32_t bytes = in.get(1) ? in.get(8) : 0;
        if (bytes == 255) bytes = in.get(24);
        in.align();

        std::vector<Macroblock> blocks(static_cast<size_t>(across) * down);
        if (!luma && blocks.size() != luma_blocks.size()) fail("planes do not match");
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (in.get(1)) fail("empty macroblock in a key frame");
            Macroblock& mb = blocks[i];
            mb.coded = static_cast<int>(in.get(size == block ? 1 : 4));
            mb.q_delta = 0;
            if (!band.q_delta_present) continue;
            if (band.q_delta_inherited) {
                if (!luma) mb.q_delta = luma_blocks[i].q_delta;
            } else if (mb.coded || (luma && (frame_flags & 8))) {
                mb.q_delta = to_signed(symbol(in, mb_book));
            }
        }
        in.align();

        int previous_dc = 0;  // each block's first coefficient is stored as the difference to the one before
        int values[64];
        const int per_mb = size == block ? 1 : 4;
        for (size_t i = 0; i < blocks.size(); ++i) {
            const int quant = kind.quant_scale[std::min(std::max(band.quantizer + blocks[i].q_delta, 0), 23)];
            const int left = static_cast<int>(i) % across * size, top = static_cast<int>(i) / across * size;
            for (int b = 0; b < per_mb; ++b) {
                int16_t* to = &pixels[static_cast<size_t>(top + b / 2 * block) * pitch + left + b % 2 * block];
                if (!(blocks[i].coded >> b & 1)) {  // flat
                    const auto flat = static_cast<int16_t>((previous_dc + 1) >> 1);
                    for (int row = 0; row < block; ++row) std::fill(to + row * pitch, to + row * pitch + block, flat);
                    continue;
                }
                read_block(in, band, kind, quant, values);
                previous_dc += values[0];
                values[0] = previous_dc;
                for (int column = 0; column < block; ++column) kind.transform(values + column, block);
                for (int row = 0; row < block; ++row) {
                    int* line = values + row * block;
                    kind.transform(line, 1);
                    for (int column = 0; column < block; ++column)
                        to[row * pitch + column] = static_cast<int16_t>((line[column] + 1) >> 1);
                }
            }
        }
        in.align();
        if ((in.pos() - start) / 8 != bytes) fail("tile size mismatch");
        if (luma) luma_blocks = std::move(blocks);
    } else if (luma) {
        luma_blocks.assign(static_cast<size_t>(across) * down, {0, 0});
    }
    in.align();

    out.resize(static_cast<size_t>(width) * height);
    for (int row = 0; row < height; ++row)
        for (int column = 0; column < width; ++column)
            out[static_cast<size_t>(row) * width + column] = static_cast<uint8_t>(
                std::min(std::max(pixels[static_cast<size_t>(row) * pitch + column] + 128, 0), 255));
}

// The header of a group of pictures, which every key frame has: the size, and the layout this decoder insists on.
void read_group_header(Bits& in, Yuv410& picture) {
    const uint32_t flags = in.get(8);
    if (flags & 1) in.get(16);  // size of the header
    if (flags & (0x20 | 0x40 | 2)) fail("password, tiles or another colour format");
    if (in.get(2) != 0 || in.get(1) != 0) fail("wavelet bands");
    const uint32_t size = in.get(4);
    int width, height;
    if (size == 15) {
        height = static_cast<int>(in.get(13));
        width = static_cast<int>(in.get(13));
    } else {
        constexpr int kSizes[15][2] = {{640, 480}, {320, 240}, {160, 120}, {704, 480}, {352, 240},
                                       {352, 288}, {176, 144}, {240, 180}, {640, 240}, {704, 240},
                                       {80, 60},   {88, 72},   {0, 0},     {0, 0},     {0, 0}};
        width = kSizes[size][0];
        height = kSizes[size][1];
    }
    if (width < 1 || height < 1 || width > 1024 || height > 1024) fail("bad picture size");
    picture.width = width;
    picture.height = height;
    for (int plane = 0; plane < 2; ++plane) {
        in.get(1);                                        // half pixel motion, which key frames do not use
        const bool one_block = in.get(1) != 0;            // per macroblock
        const int block = 8 >> in.get(1);                 // 8 or 4
        const Kind& kind = plane == 0 ? kLuma : kChroma;  // what the films have
        if (block != kind.block || (one_block ? block : 2 * block) != kind.macroblock) fail("other block sizes");
        if (in.get(1) || in.get(2)) fail("extended transform");
    }
    if (flags & 8) {
        if (in.get(3)) fail("alignment bits");
        if (in.get(1)) in.get(24);  // colour of the transparency
    }
    in.align();
    in.skip(23);
    if (in.get(1))
        while (in.get(16) & 0x8000) {
        }
    in.align();
}

}  // namespace

void decode_indeo5(const uint8_t* data, size_t size, Yuv410& picture) {
    Bits in(data, size);
    if (in.get(5) != 0x1F) fail("no picture start code");
    const uint32_t type = in.get(3);
    in.get(8);              // frame number
    if (type == 4) return;  // nothing changes
    if (type != 0) fail("not a key frame");
    Yuv410 next;  // a frame that breaks off must not leave a new size with the old planes
    read_group_header(in, next);
    const int frame_flags = static_cast<int>(in.get(8));
    if (frame_flags & 1) in.get(24);     // size of the header
    if (frame_flags & 0x10) in.get(16);  // checksum
    if (frame_flags & 0x20)
        for (uint32_t length; (length = in.get(8)) != 0;) in.skip(static_cast<int>(length) * 8);
    const Huffman mb_book = read_book(in, (frame_flags & 0x40) != 0, kMacroblockBooks);
    in.get(3);
    in.align();

    std::vector<Macroblock> luma_blocks;
    const int width = next.chroma_width(), height = next.chroma_height();
    decode_plane(in, frame_flags, mb_book, true, next.width, next.height, luma_blocks, next.y);
    decode_plane(in, frame_flags, mb_book, false, width, height, luma_blocks, next.v);
    decode_plane(in, frame_flags, mb_book, false, width, height, luma_blocks, next.u);
    picture = std::move(next);
}

}  // namespace rr
