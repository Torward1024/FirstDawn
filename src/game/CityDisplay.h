#pragma once
#include "CityScreen.h"
#include "MapArt.h"

namespace firstdawn {
void drawCityOverview(scrp::Gfx& gfx,const Game& game,const City& city,const Rect& pane,const MapArt* art,bool reveal);
int panoramaConstructionMode(const PanoramaVisual& style,const std::string& id);
void drawCityPanorama(scrp::Gfx& gfx,const Game& game,const City& city,const PanoramaVisual& style,
                      const MapArt* art,const std::string& date,bool residents=true,int construction=-1);
void drawCityFounders(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,const std::string& caption,int frame);
void drawInvasion(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,bool gunpowder,bool motor,int frame);
void drawCityProcession(scrp::Gfx& gfx,const PanoramaVisual& style,const MapArt* art,bool celebration,bool modern,int frame);
}
