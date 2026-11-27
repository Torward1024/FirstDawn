#pragma once
#include "MapArt.h"
#include "ReportLayout.h"
#include <functional>

namespace firstdawn {
enum class ReportPage { Closed, Power, Score, Science };
void paintCampaignReport(ReportPage,const Game&,const ReplayStyle&,const scrp::Localization&,
                         scrp::Gfx&,const MapArt*,const Visuals&,const std::function<void(int,int)>& scienceFace);
SDL_Color diagnosticPalette(unsigned index);
}
