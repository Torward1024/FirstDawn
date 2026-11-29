#include "FontDecoder.h"
#include <algorithm>

namespace firstdawn::civ1 {
bool decodeFont(const std::vector<uint8_t>& bytes, size_t index, FontImage& out, std::string& error) {
    auto fail = [&](const char* text) { error = text; return false; };
    auto word = [&](size_t pos) { return size_t(bytes[pos]) | size_t(bytes[pos + 1]) << 8; };
    if (bytes.size() < 2) return fail("Truncated FONTS header");
    const size_t count = word(0);
    if (!count || count > (bytes.size() - 2) / 2 || index >= count) return fail("Invalid FONTS index or offset table");
    const size_t offset = word(2 + index * 2);
    if (offset < 8 || offset > bytes.size()) return fail("Invalid FONTS offset");
    FontImage next; next.first = bytes[offset - 8]; next.last = bytes[offset - 7];
    const int stride = bytes[offset - 6], top = bytes[offset - 5], bottom = bytes[offset - 4];
    if (next.last < next.first || !stride || bottom < top) return fail("Invalid FONTS metrics");
    next.height = bottom - top + 1;
    next.spacingX = bytes[offset - 3]; next.spacingY = bytes[offset - 2];
    const size_t chars = size_t(next.last - next.first + 1), rowBytes = chars * stride;
    if (offset < 8 + chars || offset - 8 - chars < 2 + count * 2 || rowBytes > (bytes.size() - offset) / size_t(next.height)) return fail("Truncated FONTS widths or glyph rows");
    const int cellWidth = stride * 8;
    // An ordinary indexed atlas is uploaded through SCRP; the decoder owns no SDL state.
    next.image.width = cellWidth * 16; next.image.height = next.height * int((chars + 15) / 16);
    next.image.pixels.assign(size_t(next.image.width) * next.image.height, 0);
    next.image.palette[0] = {0, 0, 0, 0}; next.image.palette[1] = {255, 255, 255, 255};
    for (size_t c = 0; c < chars; ++c) {
        // Some shipped/localized sets declare widths beyond their stored row bits.
        const int advanceWidth=bytes[offset-8-chars+c];
        int width=std::min(advanceWidth,cellWidth);
        // The transparent VGA text routine includes the spacing column of the final glyph.
        const int limit=std::min(advanceWidth+next.spacingX,cellWidth);
        for (int y=0;y<next.height;++y) for (int x=width;x<limit;++x) {
            const auto bits=bytes[offset+size_t(y)*rowBytes+c*stride+x/8];
            if (bits & (0x80u>>(x%8))) width=x+1;
        }
        const int gx = int(c % 16) * cellWidth, gy = int(c / 16) * next.height;
        next.glyphs[next.first + c] = {gx, gy, width, advanceWidth + next.spacingX};
        for (int y = 0; y < next.height; ++y) for (int x = 0; x < width; ++x) {
            const auto bits = bytes[offset + size_t(y) * rowBytes + c * stride + x / 8];
            next.image.pixels[size_t(gy + y) * next.image.width + gx + x] = (bits & (0x80u >> (x % 8))) ? 1 : 0;
        }
    }
    out = std::move(next); error.clear(); return true;
}
}
