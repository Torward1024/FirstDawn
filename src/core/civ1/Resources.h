#pragma once
#include "PicDecoder.h"
#include "scrp/Json.h"
#include <map>

namespace firstdawn::civ1 {
struct ViewerConfig {
    int width = 320, height = 200, scale = 3;
    std::string initialImage = "LOGO.PIC";
    std::string fallbackPalette;
    scrp::JsonValue paletteOverrides;
};
bool loadViewerConfig(ViewerConfig& config, std::string& error);
bool loadImage(const std::string& name, const ViewerConfig& config, PicImage& out,
               std::string& paletteSource, std::string& error);
bool saveMapPage(const std::string& name);
std::vector<std::string> imageNames();
// Validate the licensed installation against the active game's resource bindings.
size_t verifyResourceBindings(std::vector<std::string>& errors);
using TextSections=std::map<std::string,std::string>;
TextSections decodeTextSections(const std::vector<uint8_t>& file);
std::vector<std::vector<std::string>> decodeCreationStory(const std::vector<uint8_t>& file);
} // namespace firstdawn::civ1
