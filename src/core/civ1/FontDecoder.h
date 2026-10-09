#pragma once
#include "scrp/IndexedImage.h"
#include <array>

namespace firstdawn::civ1 {
struct FontGlyph { int x = 0, y = 0, width = 0, advance = 0; };
struct FontImage {
    scrp::IndexedImage image;
    std::array<FontGlyph, 256> glyphs{};
    int height = 0, first = 0, last = 0, spacingX = 0, spacingY = 0;
};
bool decodeFont(const std::vector<uint8_t>& bytes, size_t index, FontImage& out, std::string& error);
}
