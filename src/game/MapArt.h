#pragma once
#include "data/Visuals.h"
#include "scrp/Gfx.h"
#include "scrp/BitmapFont.h"
#include "core/civ1/FontDecoder.h"
#include <map>

namespace firstdawn {
class MapArt {
public:
    bool load(scrp::Gfx& gfx, const Visuals& visuals, std::string& error);
    SDL_Cursor* targetCursor(int scale) const;
    bool drawNative(scrp::Gfx& gfx,const SpriteLayer& layer,int x,int y,SDL_Color tint={255,255,255,255}) const;
    SDL_Color paletteColor(int index,bool inPanorama=false) const {const auto& c=(inPanorama ? panoramaPalette_ : palette_)[size_t(index)];return {c.r,c.g,c.b,c.a};}
    bool draw(scrp::Gfx& gfx, const SpriteLayer& layer, int x, int y, int size,
              SDL_Color tint = {255, 255, 255, 255},const std::string& civilization = {}) const;
    bool drawCity(scrp::Gfx& gfx, const CityVisual& visual, uint64_t population, bool walls,
                  bool garrison, int x, int y, int size,const std::string& civilization = {},bool cityPanel=false) const;
    bool drawUnit(scrp::Gfx& gfx, const SpriteLayer& layer, const UnitActivityVisual& visual,
                  bool sentry, bool fortified, int x, int y, int size,const std::string& civilization = {}) const;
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
    std::vector<SDL_Color> cursorPixels_;
    int cursorWidth_=0,cursorHeight_=0;
    civ1::FontImage font_;
    scrp::SpriteId fontAtlas_;
    std::map<std::string, scrp::BitmapFont> fonts_;
};
std::string dosCaption(std::string value,int pixels,const MapArt* art,const std::string& font);
}
