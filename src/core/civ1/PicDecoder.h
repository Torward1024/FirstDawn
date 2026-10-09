#pragma once
#include "scrp/IndexedImage.h"
#include <string>
#include <vector>

namespace firstdawn::civ1 {
struct PicImage {
    scrp::IndexedImage image;
    bool embeddedPalette = false;
    bool packedPixels = false;
};
// PIC v3, not a general SCRP codec: the format belongs to this game's adapter.
bool decodePic(const std::vector<uint8_t>& bytes, const scrp::Palette& inherited,
               PicImage& out, std::string& error);
bool decodePalette(const std::vector<uint8_t>& bytes, scrp::Palette& inOut, std::string& error);
} // namespace firstdawn::civ1
