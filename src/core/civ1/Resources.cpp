#include "Resources.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <filesystem>

namespace firstdawn::civ1 {
bool loadViewerConfig(ViewerConfig& config, std::string& error) {
    scrp::JsonValue root;
    if (!scrp::Json::parseAsset("data/viewer.json", root, &error)) return false;
    if (!root.isObject() || root["schema_version"].type != scrp::JsonValue::Type::Number ||
        root["schema_version"].number != 1) {
        error = "viewer.json: unsupported schema_version"; return false;
    }
    for (const auto& field : root.object) {
        if (field.first != "schema_version" && field.first != "logical_width" &&
            field.first != "logical_height" && field.first != "window_scale" &&
            field.first != "initial_image" && field.first != "fallback_palette" &&
            field.first != "palette_overrides") {
            error = "viewer.json: unknown field " + field.first; return false;
        }
    }
    auto integer = [&root, &error](const char* name, int min, int max, int& out) {
        const auto& v = root[name];
        if (v.type != scrp::JsonValue::Type::Number || std::floor(v.number) != v.number ||
            v.number < min || v.number > max) {
            error = std::string("viewer.json: invalid ") + name; return false;
        }
        out = v.asInt(); return true;
    };
    if (!integer("logical_width", 1, 4096, config.width) ||
        !integer("logical_height", 1, 4096, config.height) ||
        !integer("window_scale", 1, 8, config.scale)) return false;
    if (root["initial_image"].type != scrp::JsonValue::Type::String ||
        root["initial_image"].str.empty() || !root["palette_overrides"].isObject() ||
        root["fallback_palette"].type != scrp::JsonValue::Type::String) {
        error = "viewer.json: invalid image or palette configuration"; return false;
    }
    for (const auto& kv : root["palette_overrides"].object) {
        if (kv.second.type != scrp::JsonValue::Type::String || kv.second.str.empty()) {
            error = "viewer.json: palette override must be a non-empty filename"; return false;
        }
    }
    config.initialImage = root["initial_image"].str;
    config.fallbackPalette = root["fallback_palette"].str;
    config.paletteOverrides = root["palette_overrides"];
    return true;
}

bool loadImage(const std::string& name, const ViewerConfig& config, PicImage& out,
               std::string& paletteSource, std::string& error) {
    auto palette = scrp::diagnosticPalette();
    paletteSource = "diagnostic";
    auto apply = [&](const std::string& filename) {
        std::vector<uint8_t> bytes;
        if (!scrp::Vfs::read(filename, bytes)) { error = "Missing palette: " + filename; return false; }
        if (!decodePalette(bytes, palette, error)) { error = filename + ": " + error; return false; }
        paletteSource = filename;
        return true;
    };
    if (!config.fallbackPalette.empty()) {
        if (!apply(config.fallbackPalette)) return false;
        paletteSource += " (fallback; scene palette unverified)";
    }
    auto companion = std::filesystem::u8path(name);
    companion.replace_extension(".PAL");
    if (scrp::Vfs::exists(companion.generic_u8string()) && !apply(companion.generic_u8string())) return false;
    const auto overrideName = config.paletteOverrides[name.c_str()].asString();
    if (!overrideName.empty() && !apply(overrideName)) return false;
    std::vector<uint8_t> bytes;
    if (!scrp::Vfs::read(name, bytes)) { error = "Missing image: " + name; return false; }
    if (!decodePic(bytes, palette, out, error)) { error = name + ": " + error; return false; }
    if (out.packedPixels) paletteSource = "standard EGA";
    else if (out.embeddedPalette) paletteSource = "embedded M0";
    return true;
}

std::vector<std::string> imageNames() {
    std::vector<std::string> result;
    for (const auto& name : scrp::Vfs::list()) {
        auto ext = std::filesystem::u8path(name).extension().u8string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::toupper(c)); });
        if (ext == ".PIC" || ext == ".MAP") result.push_back(name);
    }
    return result;
}
} // namespace firstdawn::civ1
