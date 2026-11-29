#pragma once
#include "Rules.h"
#include <array>
#include <functional>
#include <map>

namespace firstdawn {
struct Rect { int x = 0, y = 0, w = 16, h = 16; };
struct PanoramaVisual {
    std::map<std::string,std::string> atlases;
    std::vector<std::string> buildings,wonders;
    std::vector<Rect> wonderSources;
    std::string roadTechnology,buildingTechnology,peopleTechnology,riotTechnology,gunpowderTechnology,motorTechnology;
};
struct SpriteLayer { std::string atlas; Rect source, destination; };
struct AtlasRule {
    std::string id, palette;
    int transparent = 0;
    std::vector<std::pair<int, int>> remap;
};
struct TerrainVisual {
    std::optional<SpriteLayer> resource,shieldMark;
    std::vector<SpriteLayer> base;
    std::string atlas;
    std::vector<Rect> variants,alternateVariants;
    std::vector<std::string> connects;
};
struct CoastQuadrant {
    std::array<int, 3> bits{};
    Rect destination;
    std::array<Rect, 8> variants{};
};
struct CoastCorner { unsigned required = 0, forbidden = 0; SpriteLayer layer; };
struct FlatLayer { Rect destination; int palette = 0; };
struct FontVisual { std::string atlas; int index = 0; std::map<uint32_t, int> codepoints; };
struct CityVisual {
    std::vector<FlatLayer> background;
    SpriteLayer icon, walls;
    FlatLayer garrisonFrame;
    int populationX = 8, populationY = 5, populationColor = 5;
};
struct UnitActivityVisual {
    std::array<int,3> sentryTint{144,144,144}, fortifyColor{0,0,0};
    std::optional<SpriteLayer> fortified;
    std::array<int,3> sentryIndices{5,8,7};
    int fortifyThickness = 2;
};
struct ImprovementVisual {
    std::vector<FlatLayer> pollution;
    std::array<SpriteLayer,8> roads; // N, E, S, W, NE, SE, SW, NW
    std::array<SpriteLayer,8> railroads;
    FlatLayer isolatedRoad, isolatedRailroad;
    SpriteLayer irrigation, mine, fortress;
    std::optional<SpriteLayer> hut,pollutionSprite;
};
struct MeetingVisual {
    bool enabled=false;
    std::string backgroundAtlas,leaderAtlas,modernTechnology;
    Rect portrait{181,67,139,133};
    struct Court {std::string file;std::array<std::array<int,2>,4> offsets{};};
    std::string councilAtlas,selectionAtlas;
    std::map<std::string,Court> courts;
    std::map<std::string,std::array<int,2>> faces;
    std::map<std::string,std::string> portraits;
    std::map<std::string,std::array<std::string,2>> backgrounds;
};
struct Visuals {
    MeetingVisual meeting;
    SpriteLayer dialogPattern;
    SpriteLayer cityPattern;
    PanoramaVisual panorama;
    std::vector<SpriteLayer> combatFrames,nuclearFrames;
    SpriteLayer normalCursor,targetCursor;
    std::vector<SpriteLayer> fogEdges;
    bool cityRenameButton=false;
    std::map<std::string,SpriteLayer> cityResources, buildingIcons;
    std::map<std::string,int> cityColors{{"background",9},{"border",1},{"text",15},{"edge",7},{"exit",12},{"exit_text",4},{"attention",14},{"edit_background",15},{"edit_border",11},{"edit_text",0}};
    std::array<SpriteLayer,2> citizens;
    std::array<SpriteLayer,2> happyCitizens, unhappyCitizens;
    std::array<SpriteLayer,3> specialists;
    std::vector<AtlasRule> atlases;
    std::map<std::string, TerrainVisual> terrains;
    std::map<std::string, SpriteLayer> units;
    UnitActivityVisual unitActivity;
    ImprovementVisual improvements;
    CityVisual city;
    std::string fontAtlas;
    int fontIndex = 0;
    std::map<std::string, FontVisual> fonts;
    std::string coastAtlas, waterTerrain;
    std::vector<CoastQuadrant> quadrants;
    std::vector<CoastCorner> corners;
    std::array<SpriteLayer, 4> riverMouths;
    std::vector<std::string> rivers;
    std::array<int, 3> unexploredTint{255, 255, 255};
    std::string civilization;
    std::map<std::string,std::array<int,2>> civilizationColors; // Light/dark palette indices.
    std::map<std::string,std::map<std::string,std::string>> civilizationAtlases;
    std::vector<FlatLayer> civilizationBaseBackground;
    bool selectCivilization(const std::string& id);
    bool parse(const scrp::JsonValue& root, const Rules& rules, std::string& error);
    bool load(const Rules& rules, std::string& error);
    // Neighbor order: N, E, S, W, NE, SE, SW, NW; empty means undiscovered/outside.
    std::vector<SpriteLayer> tileLayers(const std::string& terrain, const std::array<std::string, 8>& neighbors,bool alternate=false) const;
    std::vector<SpriteLayer> allLayers() const;
};
} // namespace firstdawn
