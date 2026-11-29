#pragma once
#include <cstdint>
#include <vector>

namespace firstdawn::test {
inline void le16(std::vector<uint8_t>& bytes, unsigned v) { bytes.push_back(uint8_t(v)); bytes.push_back(uint8_t(v>>8)); }
inline std::vector<uint8_t> imageBlock(const std::vector<unsigned>& codes, int w, int h, bool packed = false, int maxBits = 11) {
    std::vector<uint8_t> payload; le16(payload,w); le16(payload,h); payload.push_back(uint8_t(maxBits));
    // Codes supplied explicitly: this fixture writer only packs bits, it is not an encoder.
    uint32_t bits = 0; int available = 0, width = 9, count = 0, threshold = 256;
    for (unsigned code : codes) {
        bits |= code << available; available += width;
        while (available >= 8) { payload.push_back(uint8_t(bits)); bits >>= 8; available -= 8; }
        if (++count == threshold) {
            count = 0; threshold *= 2;
            if (++width > maxBits) { width = 9; threshold = 256; }
        }
    }
    if (available) payload.push_back(uint8_t(bits));
    std::vector<uint8_t> result{'X', uint8_t(packed ? '1' : '0')};
    le16(result, unsigned(payload.size())); result.insert(result.end(), payload.begin(), payload.end());
    return result;
}
}
