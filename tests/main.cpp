#include "core/civ1/PicDecoder.h"
#include "core/civ1/Resources.h"
#include "core/civ1/FontDecoder.h"
#include "scrp/Vfs.h"
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <filesystem>
#include <fstream>

namespace civ = firstdawn::civ1;
namespace {
int checks = 0;
void check(bool value, const char* expression, int line) {
    ++checks;
    if (!value) throw std::runtime_error(std::string("Line ")+std::to_string(line)+": "+expression);
}
#define CHECK(x) check((x), #x, __LINE__)
void le16(std::vector<uint8_t>& bytes, unsigned v) { bytes.push_back(uint8_t(v)); bytes.push_back(uint8_t(v>>8)); }
std::vector<uint8_t> imageBlock(const std::vector<unsigned>& codes, int w, int h, bool packed = false, int maxBits = 11) {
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
void codecTests() {
    civ::PicImage image; std::string error; const auto palette = scrp::diagnosticPalette();
    CHECK(civ::decodePic(imageBlock({1,2,3},3,1),palette,image,error));
    CHECK(image.image.pixels == std::vector<uint8_t>({1,2,3}));
    // LZW's code == next special case and a reference to a previously built entry.
    CHECK(civ::decodePic(imageBlock({65,257,258},6,1),palette,image,error));
    CHECK(image.image.pixels == std::vector<uint8_t>(6,65));
    CHECK(civ::decodePic(imageBlock({5,0x90,4,0x90,0},5,1),palette,image,error));
    CHECK(image.image.pixels == std::vector<uint8_t>({5,5,5,5,0x90}));
    CHECK(civ::decodePic(imageBlock({0x21,0x03,0x54,0x06},3,2,true),palette,image,error));
    CHECK(image.image.pixels == std::vector<uint8_t>({1,2,3,4,5,6}));
    // Cross all width changes and two implicit resets using explicit literal codes.
    for (int bits : {9,10,11}) {
        std::vector<unsigned> codes(4096); std::vector<uint8_t> expected(4096);
        for (size_t i = 0; i < codes.size(); ++i) codes[i] = expected[i] = uint8_t(i%128);
        CHECK(civ::decodePic(imageBlock(codes,64,64,false,bits),palette,image,error));
        CHECK(image.image.pixels == expected);
    }
    CHECK(!civ::decodePic(imageBlock({300},1,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({1,400},2,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({0x90},1,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({0x90,3},2,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({1,0x90,255},1,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({1},2,1),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({1},1,1,false,12),palette,image,error));
    CHECK(!civ::decodePic(imageBlock({1},0,1),palette,image,error));
    auto fixture = imageBlock({1,2},2,1);
    for (size_t n = 0; n < fixture.size(); ++n)
        CHECK(!civ::decodePic(std::vector<uint8_t>(fixture.begin(),fixture.begin()+n),palette,image,error));
    CHECK(!image.image.valid());
    auto duplicate = imageBlock({1},1,1);
    duplicate.insert(duplicate.end(),fixture.begin(),fixture.end());
    CHECK(!civ::decodePic(duplicate,palette,image,error));
    // A partial palette may appear after image data; inherited entries survive.
    auto withPalette = imageBlock({1},1,1);
    const std::vector<uint8_t> pal{'M','0',5,0,1,1,63,0,0};
    withPalette.insert(withPalette.end(),pal.begin(),pal.end());
    CHECK(civ::decodePic(withPalette,palette,image,error));
    CHECK(image.embeddedPalette && image.image.palette[1].r == 255 && image.image.palette[1].b == 0);
    CHECK(image.image.palette[2].g == palette[2].g);
    auto changed = palette;
    CHECK(civ::decodePalette(pal,changed,error));
    CHECK(changed[1].r == 255);
    auto invalid = pal; invalid.back() = 64;
    CHECK(!civ::decodePalette(invalid,changed,error));
    CHECK(changed[1].r == 255 && changed[1].b == 0);
}
void configTests() {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path()/
        ("firstdawn-config-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(root/"data");
    struct Cleanup {
        fs::path root;
        ~Cleanup() {
            scrp::Vfs::unmountAll(); std::error_code ec;
            fs::remove(root/"data/viewer.json",ec); fs::remove(root/"data",ec); fs::remove(root,ec);
        }
    } cleanup{root};
    CHECK(scrp::Vfs::mountDir(root.u8string()));
    const std::string suffix = ",\"logical_width\":320,\"logical_height\":200,\"window_scale\":3,"
        "\"initial_image\":\"TEST.PIC\",\"fallback_palette\":\"\",\"palette_overrides\":{}}";
    auto load = [&](const std::string& text) {
        { std::ofstream(root/"data/viewer.json") << text; }
        civ::ViewerConfig config; std::string error;
        return civ::loadViewerConfig(config,error);
    };
    CHECK(load("{\"schema_version\":1"+suffix));
    CHECK(!load("{\"schema_version\":true"+suffix));
    CHECK(!load("{\"schema_version\":1,\"window_sclae\":5"+suffix));
    CHECK(!load("{\"schema_version\":1,\"window_scale\":0"+suffix));
    CHECK(!load("{\"schema_version\":1,\"logical_width\":320.5}"));
}
void fontTests() {
    // Two handwritten glyphs stored across shared rows, not generated by a font encoder.
    const std::vector<uint8_t> bytes{1,0,14,0,3,2,65,66,1,0,1,1,1,0,0xA0,0xC0,0xE0,0x40};
    civ::FontImage font; std::string error;
    CHECK(civ::decodeFont(bytes,0,font,error)); CHECK(font.first == 65 && font.last == 66 && font.height == 2);
    CHECK(font.glyphs[65].width == 3 && font.glyphs[66].advance == 3);
    CHECK(font.spacingX == 1 && font.spacingY == 1);
    CHECK(font.image.pixels[0] == 1 && font.image.pixels[1] == 0 && font.image.pixels[2] == 1);
    CHECK(font.image.pixels[8] == 1 && font.image.pixels[9] == 1);
    CHECK(font.image.pixels[font.image.width + 8] == 0 && font.image.pixels[font.image.width + 9] == 1);
    const auto before = font.image.pixels;
    CHECK(!civ::decodeFont(bytes,1,font,error)); CHECK(font.image.pixels == before);
    for (size_t n = 0; n < bytes.size(); ++n) CHECK(!civ::decodeFont(std::vector<uint8_t>(bytes.begin(),bytes.begin()+n),0,font,error));
    auto wide = bytes; wide[4] = 9; CHECK(civ::decodeFont(wide,0,font,error)); CHECK(font.glyphs[65].width == 8 && font.glyphs[65].advance==10);
    auto spaced = bytes; spaced[11] = 2; CHECK(civ::decodeFont(spaced,0,font,error)); CHECK(font.glyphs[66].advance == 4);
    auto bad = bytes; bad[2] = 5; CHECK(!civ::decodeFont(bad,0,font,error));
    bad = bytes; bad[7] = 0; CHECK(!civ::decodeFont(bad,0,font,error));
    bad = bytes; bad[10] = 255; CHECK(!civ::decodeFont(bad,0,font,error));
}
}
int main() {
    try { codecTests(); fontTests(); configTests(); std::cout << "FirstDawn: " << checks << " checks passed\n"; return 0; }
    catch (const std::exception& e) { std::cerr << "Codec test failure: " << e.what() << '\n'; return 1; }
}
