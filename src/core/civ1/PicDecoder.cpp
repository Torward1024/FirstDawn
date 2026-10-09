#include "PicDecoder.h"
#include <algorithm>
#include <array>

namespace firstdawn::civ1 {
namespace {
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (uint16_t(p[1]) << 8)); }
bool fail(std::string& error, const char* message) { error = message; return false; }

bool paletteBlock(const uint8_t* p, size_t n, scrp::Palette& palette, std::string& error) {
    if (n < 2 || p[1] < p[0] || n != 2 + size_t(p[1]-p[0]+1)*3)
        return fail(error, "Invalid M0 palette range or length");
    for (int i = p[0]; i <= p[1]; ++i) {
        const auto* rgb = p+2+(i-p[0])*3;
        if (rgb[0] > 63 || rgb[1] > 63 || rgb[2] > 63)
            return fail(error, "Palette is not a Civ1 VGA 6-bit palette");
        auto scale = [](uint8_t v) { return uint8_t((v << 2) | (v >> 4)); };
        palette[i] = {scale(rgb[0]), scale(rgb[1]), scale(rgb[2]), 255};
    }
    return true;
}

// Bit widths change after 256, 512 and 1024 codes; dictionary reset is implicit.
// This is MicroProse LZW, not GIF LZW (no clear/end codes).
bool unpack(const uint8_t* p, size_t n, int maxBits, size_t expected,
            std::vector<uint8_t>& pixels, std::string& error) {
    if (maxBits < 9 || maxBits > 11) return fail(error, "Unsupported PIC LZW code width");
    std::array<std::vector<uint8_t>, 2048> table;
    auto reset = [&table]() {
        for (auto& entry : table) entry.clear();
        for (int i = 0; i < 256; ++i) table[i].push_back(uint8_t(i));
    };
    reset();
    int next = 257, width = 9, counter = 0, threshold = 256;
    size_t bit = 0;
    std::vector<uint8_t> previous;
    bool rleFlag = false;
    pixels.clear();
    pixels.reserve(expected);
    auto emit = [&](uint8_t value) {
        if (rleFlag) {
            rleFlag = false;
            if (!value) {
                if (pixels.size() >= expected) return false;
                pixels.push_back(0x90);
            } else {
                if (pixels.empty() || size_t(value-1) > expected-pixels.size()) return false;
                pixels.insert(pixels.end(), size_t(value-1), pixels.back());
            }
        } else if (value == 0x90) rleFlag = true;
        else {
            if (pixels.size() >= expected) return false;
            pixels.push_back(value);
        }
        return true;
    };
    while (bit+width <= n*8) {
        uint32_t buffer = 0;
        const size_t byte = bit/8;
        for (size_t i = 0; i < 3 && byte+i < n; ++i) buffer |= uint32_t(p[byte+i]) << (8*i);
        const int code = int((buffer >> (bit%8)) & ((1u << width)-1));
        bit += width;
        std::vector<uint8_t> word;
        if (previous.empty()) {
            if (code >= 256) return fail(error, "Invalid first LZW code");
            word = table[code];
        } else if (code < next && !table[code].empty()) word = table[code];
        else if (code == next) { word = previous; word.push_back(previous.front()); }
        else return fail(error, "Invalid LZW dictionary reference");
        for (const auto value : word)
            if (!emit(value)) return fail(error, "Invalid RLE run or image output exceeds dimensions");
        if (!previous.empty()) {
            if (next >= (1 << maxBits)) return fail(error, "LZW dictionary overflow");
            table[next] = previous;
            table[next++].push_back(word.front());
        }
        previous = std::move(word);
        if (++counter == threshold) {
            counter = 0; threshold *= 2;
            if (++width > maxBits) {
                reset(); next = 257; width = 9; threshold = 256; previous.clear();
            }
        }
    }
    if (rleFlag) return fail(error, "Truncated RLE escape");
    if (pixels.size() != expected) return fail(error, "Decoded image length differs from dimensions");
    // The final code may leave up to seven padding bits.
    if (n*8-bit >= 8) return fail(error, "Truncated LZW code");
    return true;
}
} // namespace

bool decodePalette(const std::vector<uint8_t>& bytes, scrp::Palette& inOut, std::string& error) {
    auto result = inOut;
    bool found = false;
    for (size_t pos = 0; pos < bytes.size();) {
        if (bytes.size()-pos < 4) return fail(error, "Truncated PAL block header");
        const auto n = le16(bytes.data()+pos+2);
        if (n > bytes.size()-pos-4) return fail(error, "Truncated PAL block");
        if (bytes[pos] == 'M' && bytes[pos+1] == '0') {
            if (found) return fail(error, "Duplicate M0 palette");
            if (!paletteBlock(bytes.data()+pos+4, n, result, error)) return false;
            found = true;
        }
        pos += 4+n;
    }
    if (!found) return fail(error, "No M0 palette block");
    inOut = result;
    return true;
}

bool decodePic(const std::vector<uint8_t>& bytes, const scrp::Palette& inherited,
               PicImage& out, std::string& error) {
    out = {};
    PicImage result;
    result.image.palette = inherited;
    bool imageFound = false;
    for (size_t pos = 0; pos < bytes.size();) {
        if (bytes.size()-pos < 4) return fail(error, "Truncated PIC block header");
        const auto n = le16(bytes.data()+pos+2);
        if (n > bytes.size()-pos-4) return fail(error, "Truncated PIC block");
        const auto* block = bytes.data()+pos+4;
        const char type = char(bytes[pos]), sub = char(bytes[pos+1]);
        if (type == 'M' && sub == '0') {
            if (result.embeddedPalette) return fail(error, "Duplicate M0 palette");
            if (!paletteBlock(block, n, result.image.palette, error)) return false;
            result.embeddedPalette = true;
        } else if (type == 'X' && (sub == '0' || sub == '1')) {
            if (imageFound || n < 5) return fail(error, "Duplicate or invalid PIC image block");
            imageFound = true;
            result.image.width = le16(block); result.image.height = le16(block+2);
            const int w = result.image.width, h = result.image.height;
            if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || size_t(w)*h > 4*1024*1024)
                return fail(error, "Invalid or excessive PIC dimensions");
            result.packedPixels = sub == '1';
            const size_t row = result.packedPixels ? size_t((w+1)/2) : size_t(w);
            std::vector<uint8_t> decoded;
            if (!unpack(block+5, n-5, block[4], row*h, decoded, error)) return false;
            if (!result.packedPixels) result.image.pixels = std::move(decoded);
            else {
                result.image.pixels.reserve(size_t(w)*h);
                for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                    const uint8_t pair = decoded[size_t(y)*row+x/2];
                    result.image.pixels.push_back(uint8_t((pair >> ((x%2)*4)) & 15));
                }
            }
        } else if (!((type == 'C' || type == 'E') && sub == '0')) {
            return fail(error, "Unsupported PIC block tag");
        }
        // C0/E0 describe hardware dithering; native VGA gallery does not use them.
        pos += 4+n;
    }
    if (!imageFound) return fail(error, "No X0/X1 image block");
    if (result.packedPixels) result.image.palette = scrp::diagnosticPalette();
    out = std::move(result);
    return true;
}
} // namespace firstdawn::civ1
