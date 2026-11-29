#pragma once
#include "data/Visuals.h"
#include "scrp/Gfx.h"
#include "scrp/BitmapFont.h"
#include "core/civ1/FontDecoder.h"
#include <map>
#include <optional>

namespace firstdawn {
class MapArt {
public:
    void sentryGround(bool on) {sentryGround_=on;}
    bool load(scrp::Gfx& gfx, const Visuals& visuals, std::string& error);
    SDL_Cursor* cursor(bool targeting,int scale) const;
    bool drawNative(scrp::Gfx& gfx,const SpriteLayer& layer,int x,int y,SDL_Color tint={255,255,255,255}) const;
    SDL_Color paletteColor(int index,bool inPanorama=false) const {const auto& c=(inPanorama ? panoramaPalette_ : palette_)[size_t(index)];return {c.r,c.g,c.b,c.a};}
    bool draw(scrp::Gfx& gfx, const SpriteLayer& layer, int x, int y, int size,
              SDL_Color tint = {255, 255, 255, 255},const std::string& civilization = {}) const;
    bool drawCity(scrp::Gfx& gfx, const CityVisual& visual, uint64_t population, bool walls,
                  bool garrison, int x, int y, int size,const std::string& civilization = {},bool cityPanel=false,const SpriteLayer* disorder=nullptr) const;
    bool drawUnit(scrp::Gfx& gfx, const SpriteLayer& layer, const UnitActivityVisual& visual,
                  bool sentry, bool fortified, int x, int y, int size,const std::string& civilization = {},
                  const std::string& marker={},bool work=false,int ink=15) const;
    bool drawImprovements(scrp::Gfx& gfx,const ImprovementVisual& visual,bool road,
                              bool mine,bool pollution,bool railroad,bool fortress,bool hut,unsigned connections,unsigned rails,
                          const SpriteLayer* resource,int x,int y,int size,SDL_Color tint = {255,255,255,255}) const;
    int textWidth(const std::string& text, const std::string& role = "body") const;
    bool drawText(scrp::Gfx& gfx, int x, int y, const std::string& text, SDL_Color color,
                  int maxWidth, const std::string& role = "body") const;
private:
    std::map<std::string, scrp::SpriteId> atlases_;
    std::map<std::string,std::map<std::string,scrp::SpriteId>> civilizationAtlases_;
    std::map<std::string,CityVisual> civilizationCities_;
    scrp::Palette palette_{},panoramaPalette_{};
    struct CursorImage {int w=0,h=0;std::vector<SDL_Color> pixels;};
    std::array<CursorImage,2> cursors_{};
    std::map<std::string,int> sentryOffsets_;
    bool sentryGround_=false;
    civ1::FontImage font_;
    scrp::SpriteId fontAtlas_;
    struct TextFace {
        scrp::BitmapFont full;
        std::optional<scrp::BitmapFont> inside;
        bool draw(scrp::Gfx& gfx,int x,int y,std::string_view text,SDL_Color color) const;
    };
    std::map<std::string,TextFace> fonts_;
};
std::string dosCaption(std::string value,int pixels,const MapArt* art,const std::string& font);
}
