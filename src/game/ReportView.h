#pragma once
#include "MapArt.h"
#include "ReportLayout.h"

namespace firstdawn {
enum class ReportPage { Closed, Power, Score };
void paintCampaignReport(ReportPage,const Game&,const ReplayStyle&,const scrp::Localization&,
                         scrp::Gfx&,const MapArt*,const Visuals&);
SDL_Color diagnosticPalette(unsigned index);
}
