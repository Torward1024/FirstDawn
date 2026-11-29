#include "Resources.h"
#include "scrp/Vfs.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <filesystem>
#include <set>

namespace firstdawn::civ1 {
namespace {
std::vector<std::string> dosLines(const std::vector<uint8_t>& bytes,size_t offset) {
    std::vector<std::string> lines;
    std::string line;
    for (size_t i=offset;i<bytes.size() && bytes[i]!=26;++i) {
        if (bytes[i]=='\r' || bytes[i]=='\n') {
            if (!line.empty()) {lines.push_back(std::move(line));line.clear();}
        } else line+=char(bytes[i]);
    }
    if (!line.empty()) lines.push_back(std::move(line));
    return lines;
}
}
TextSections decodeTextSections(const std::vector<uint8_t>& bytes) {
    TextSections result;
    std::vector<std::string> keys;
    std::string body;
    auto store=[&]() {
        for (const auto& key:keys) result.emplace(key,body);
        keys.clear();body.clear();
    };
    // The DOS lookup cache occupies the first 512 bytes plus its line breaks.
    // The section names remain authoritative when the cache is empty or stale.
    for (const auto& line:dosLines(bytes,512)) {
        if (line.front()=='*') {
            if (!body.empty()) store();
            const auto key=line.substr(1);
            if (key=="END") break;
            if (!key.empty()) keys.push_back(key);
        } else if (!keys.empty()) {
            if (!body.empty()) body+=' ';
            body+=line;
        }
    }
    if (!body.empty()) store();
    return result;
}
std::vector<std::vector<std::string>> decodeCreationStory(const std::vector<uint8_t>& bytes) {
    std::vector<std::vector<std::string>> pages;
    for (const auto& line:dosLines(bytes,0)) {
        if (line=="_") pages.emplace_back();
        else if (!pages.empty()) pages.back().push_back(line);
    }
    return pages;
}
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

bool saveMapPage(const std::string& name) {
    auto file=std::filesystem::u8path(name).filename().u8string();
    std::transform(file.begin(),file.end(),file.begin(),[](unsigned char c){return char(std::toupper(c));});
    return file.size()==10 && file.compare(0,5,"CIVIL")==0 && file[5]>='0' && file[5]<='9' && file.compare(6,4,".MAP")==0;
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
    if (saveMapPage(name)) paletteSource="save map data (gallery visualization)";
    else if (out.packedPixels) paletteSource = "standard EGA";
    else if (out.embeddedPalette) paletteSource = "embedded M0";
    return true;
}

namespace {
void collectDosFiles(const scrp::JsonValue& node,std::set<std::string>& files) {
    auto collect=[&](const std::string& name) {
        auto ext=std::filesystem::u8path(name).extension().u8string();
        std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::toupper(c));});
        if (ext==".PIC" || ext==".PAL" || ext==".TXT" || ext==".CV" || ext==".CVL" || ext==".MAP") files.insert(name);
    };
    if (node.type==scrp::JsonValue::Type::String) collect(node.str);
    for (const auto& [name,value]:node.object) {collect(name);collectDosFiles(value,files);}
    for (const auto& value:node.array) collectDosFiles(value,files);
}
}
size_t verifyResourceBindings(std::vector<std::string>& errors) {
    scrp::JsonValue manifest;
    std::string error;
    if (!scrp::Json::parseAsset("data/dos_resources.json",manifest,&error)) {errors.push_back(error);return 0;}
    for (const char* field:{"binding_files","sound_devices","scene_palettes"}) if (!manifest[field].isArray() || !manifest[field].size()) {
        errors.push_back(std::string("Invalid DOS resource list: ")+field);return 0;
    }
    std::set<std::string> files;
    collectDosFiles(manifest["sound_devices"],files);collectDosFiles(manifest["scene_palettes"],files);
    for (const auto& path:manifest["binding_files"].array) {
        scrp::JsonValue bindings;
        if (!scrp::Json::parseAsset(path.str,bindings,&error)) {errors.push_back(error);continue;}
        collectDosFiles(bindings,files);
        if (!bindings.contains("order_errors")) continue;
        std::vector<uint8_t> bytes;
        const auto& errorFile=bindings["text_files"].at(6).str;
        if (!scrp::Vfs::read(errorFile,bytes)) continue;
        const auto sections=decodeTextSections(bytes);
        for (const auto& entry:bindings["order_errors"].object) {
            const auto it=sections.find(entry.second.str);
            if (it==sections.end() || it->second.empty()) errors.push_back(errorFile+" has no text for "+entry.second.str);
        }
    }
    size_t found=0;
    for (const auto& file:files) {
        if (scrp::Vfs::exists(file)) ++found;
        else errors.push_back("Missing bound DOS resource: "+file);
    }
    return found;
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
